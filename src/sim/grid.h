// sim/grid.h
// Warehouse map and storage inventory. The grid is the shared source of truth
// for cell types, rack access points and slot occupancy; rendering reads it but
// never mutates simulation state.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "config.h"
#include "math_utils.h"

enum class Cell : std::uint8_t {
    Aisle,
    Rack,
    Bay,
    Charger,
};

struct Int2 {
    int x = 0;
    int z = 0;
};

inline bool operator==(const Int2& a, const Int2& b) {
    return a.x == b.x && a.z == b.z;
}

inline bool operator!=(const Int2& a, const Int2& b) {
    return !(a == b);
}

struct Slot {
    bool occupied = false;
    bool reserved = false;     // held by a pending/assigned task
    std::uint8_t variant = 0;  // 0..2 selects box_cardboard_a/b/c
};

class Grid {
public:
    Grid() = default;

    // Parses cfg::kMapRows, finds an aisle access cell for every rack cell and
    // deterministically pre-fills about 60% of rack slots.
    void generate();

    bool inBounds(int x, int z) const {
        return x >= 0 && x < width() && z >= 0 && z < height();
    }

    Cell cellAt(int x, int z) const;
    bool isRack(int x, int z) const;
    bool isDrivable(int x, int z) const;  // aisles, bay and chargers

    // Access cell is the adjacent aisle a robot drives to before reaching the
    // rack cell. Returns {-1,-1} for non-rack or unreachable cells.
    Int2 accessCell(int x, int z) const;
    bool hasAccess(int x, int z) const;

    // All adjacent aisle cells a robot can use to reach a rack cell. Most racks
    // have one or two; the dispatcher uses this list to spread traffic.
    std::vector<Int2> accessCandidates(int x, int z) const;

    int width() const { return cfg::kGridWidth; }
    int height() const { return cfg::kGridHeight; }
    int levels() const { return cfg::kRackLevels; }
    float cellSize() const { return cfg::kCellSize; }

    float shelfHeight(int level) const;
    Vec3 cellCenter(int x, int z) const;
    Vec3 slotCenter(int x, int z, int level) const;

    Slot& slot(int x, int z, int level);
    const Slot& slot(int x, int z, int level) const;

    int rackCellCount() const { return static_cast<int>(rackCells_.size()); }
    int bayCellCount() const { return static_cast<int>(bayCells_.size()); }
    int chargerCellCount() const { return static_cast<int>(chargerCells_.size()); }
    int totalSlotCount() const { return rackCellCount() * levels(); }
    int occupiedSlotCount() const;

    const std::vector<Int2>& rackCells() const { return rackCells_; }
    const std::vector<Int2>& bayCells() const { return bayCells_; }
    const std::vector<Int2>& chargerCells() const { return chargerCells_; }

private:
    std::size_t index(int x, int z) const {
        return static_cast<std::size_t>(z) * static_cast<std::size_t>(width()) +
               static_cast<std::size_t>(x);
    }

    std::size_t slotIndex(int x, int z, int level) const {
        return (static_cast<std::size_t>(z) * static_cast<std::size_t>(width()) +
                static_cast<std::size_t>(x)) *
                   static_cast<std::size_t>(levels()) +
               static_cast<std::size_t>(level);
    }

    void findAccessCells();
    void fillInventory();

    std::vector<Cell> cells_;
    std::vector<Int2> accessCells_;
    std::vector<Slot> slots_;
    std::vector<Int2> rackCells_;
    std::vector<Int2> bayCells_;
    std::vector<Int2> chargerCells_;
};
