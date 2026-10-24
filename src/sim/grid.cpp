// sim/grid.cpp
#include "sim/grid.h"

#include <cstdio>
#include <cstring>
#include <random>

namespace {

Cell parseCell(char c) {
    switch (c) {
        case '#': return Cell::Rack;
        case 'B': return Cell::Bay;
        case 'C': return Cell::Charger;
        case '.':
        case '\0': return Cell::Aisle;
        default:   return Cell::Aisle;
    }
}

}  // namespace

void Grid::generate() {
    cells_.assign(static_cast<std::size_t>(width()) * static_cast<std::size_t>(height()),
                  Cell::Aisle);
    accessCells_.assign(cells_.size(), Int2{-1, -1});
    slots_.assign(static_cast<std::size_t>(width()) * static_cast<std::size_t>(height()) *
                      static_cast<std::size_t>(levels()),
                  Slot{});
    rackCells_.clear();
    bayCells_.clear();
    chargerCells_.clear();

    int badRows = 0;
    for (int z = 0; z < height(); ++z) {
        const std::size_t rowLength = std::strlen(cfg::kMapRows[z]);
        if (rowLength != static_cast<std::size_t>(width())) {
            ++badRows;
            std::fprintf(stderr,
                         "[grid] map row %d has %zu characters; expected %d\n",
                         z, rowLength, width());
        }

        for (int x = 0; x < width(); ++x) {
            const Cell cell = parseCell(cfg::kMapRows[z][x]);
            cells_[index(x, z)] = cell;
            if (cell == Cell::Rack) {
                rackCells_.push_back(Int2{x, z});
            } else if (cell == Cell::Bay) {
                bayCells_.push_back(Int2{x, z});
            } else if (cell == Cell::Charger) {
                chargerCells_.push_back(Int2{x, z});
            }
        }
    }

    if (badRows > 0) {
        std::fprintf(stderr, "[grid] %d malformed map row(s); using aisle for bad cells\n",
                     badRows);
    }

    findAccessCells();
    fillInventory();

    std::printf("[grid] %dx%d cells: %d rack, %d bay, %d charger; "
                "%d/%d slots occupied\n",
                width(), height(), rackCellCount(), bayCellCount(),
                chargerCellCount(), occupiedSlotCount(), totalSlotCount());
    std::fflush(stdout);
}

Cell Grid::cellAt(int x, int z) const {
    if (!inBounds(x, z)) {
        return Cell::Aisle;
    }
    return cells_[index(x, z)];
}

bool Grid::isRack(int x, int z) const {
    return inBounds(x, z) && cells_[index(x, z)] == Cell::Rack;
}

bool Grid::isDrivable(int x, int z) const {
    return inBounds(x, z) && cells_[index(x, z)] != Cell::Rack;
}

Int2 Grid::accessCell(int x, int z) const {
    if (!inBounds(x, z)) {
        return Int2{-1, -1};
    }
    return accessCells_[index(x, z)];
}

bool Grid::hasAccess(int x, int z) const {
    const Int2 access = accessCell(x, z);
    return access.x >= 0 && access.z >= 0;
}

std::vector<Int2> Grid::accessCandidates(int x, int z) const {
    static const Int2 kOffsets[4] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1},
    };

    std::vector<Int2> candidates;
    if (!isRack(x, z)) {
        return candidates;
    }
    for (const Int2& offset : kOffsets) {
        const int ax = x + offset.x;
        const int az = z + offset.z;
        if (inBounds(ax, az) && cellAt(ax, az) == Cell::Aisle) {
            candidates.push_back(Int2{ax, az});
        }
    }
    return candidates;
}

float Grid::shelfHeight(int level) const {
    if (level < 0 || level >= levels()) {
        return 0.0f;
    }
    return cfg::kRackShelfHeights[level];
}

Vec3 Grid::cellCenter(int x, int z) const {
    return Vec3{(static_cast<float>(x) + 0.5f) * cellSize(),
                0.0f,
                (static_cast<float>(z) + 0.5f) * cellSize()};
}

Vec3 Grid::slotCenter(int x, int z, int level) const {
    const Vec3 center = cellCenter(x, z);
    return Vec3{center.x,
                shelfHeight(level) + 0.5f * cfg::kBoxSize[1],
                center.z};
}

Slot& Grid::slot(int x, int z, int level) {
    return slots_[slotIndex(x, z, level)];
}

const Slot& Grid::slot(int x, int z, int level) const {
    return slots_[slotIndex(x, z, level)];
}

int Grid::occupiedSlotCount() const {
    int count = 0;
    for (const Slot& s : slots_) {
        if (s.occupied) {
            ++count;
        }
    }
    return count;
}

void Grid::findAccessCells() {
    // Priority order: left, right, north, south. The map has aisles on both
    // sides of every rack column, so this is deterministic and close to the
    // robot's natural approach.
    static const Int2 kOffsets[4] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1},
    };

    int missing = 0;
    for (const Int2& rack : rackCells_) {
        Int2 access{-1, -1};
        for (const Int2& offset : kOffsets) {
            const int ax = rack.x + offset.x;
            const int az = rack.z + offset.z;
            if (inBounds(ax, az) && cellAt(ax, az) == Cell::Aisle) {
                access = Int2{ax, az};
                break;
            }
        }
        accessCells_[index(rack.x, rack.z)] = access;
        if (access.x < 0) {
            ++missing;
        }
    }

    if (missing > 0) {
        std::fprintf(stderr,
                     "[grid] WARNING: %d rack cell(s) have no adjacent aisle access\n",
                     missing);
    }

    std::printf("[grid] access cells: %d/%d rack cells have an adjacent aisle\n",
                rackCellCount() - missing, rackCellCount());
    std::fflush(stdout);
}

void Grid::fillInventory() {
    std::mt19937 rng(cfg::kInventorySeed);
    std::bernoulli_distribution occupied(static_cast<double>(cfg::kRackFillRatio));
    std::uniform_int_distribution<int> variant(0, 2);

    for (const Int2& rack : rackCells_) {
        for (int level = 0; level < levels(); ++level) {
            Slot& s = slot(rack.x, rack.z, level);
            s.occupied = occupied(rng);
            s.variant = static_cast<std::uint8_t>(variant(rng));
        }
    }
}
