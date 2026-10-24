// tests/test_grid.cpp
// Phase 3 grid checks: map parsing, rack access, deterministic inventory and
// slot-centre geometry. This test needs no GL context.
#include <cstdio>

#include "config.h"
#include "sim/grid.h"

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

}  // namespace

int main() {
    Grid grid;
    grid.generate();

    expect(grid.width() == cfg::kGridWidth, "grid width comes from config");
    expect(grid.height() == cfg::kGridHeight, "grid height comes from config");
    expect(grid.rackCellCount() == 90, "map contains 90 rack cells");
    expect(grid.bayCellCount() == 9, "map contains 9 delivery-bay cells");
    expect(grid.chargerCellCount() == 5, "map contains 5 charger cells");
    expect(grid.totalSlotCount() == 90 * cfg::kRackLevels, "slot count is rack cells x levels");

    const int occupied = grid.occupiedSlotCount();
    expect(occupied >= 180 && occupied <= 252, "inventory is about 60% full");

    expect(grid.cellAt(0, 0) == Cell::Charger, "row 0 starts with a charger");
    expect(grid.cellAt(1, 2) == Cell::Rack, "rack block starts at (1,2)");
    expect(grid.cellAt(0, 2) == Cell::Aisle, "aisle left of the first rack block");
    expect(grid.cellAt(21, 5) == Cell::Bay, "delivery bay starts at (21,5)");
    expect(grid.cellAt(-1, 0) == Cell::Aisle, "out-of-bounds cells read as aisle");
    expect(!grid.isRack(-1, 0), "out-of-bounds cells are not racks");

    int missingAccess = 0;
    int badAccess = 0;
    for (const Int2& rack : grid.rackCells()) {
        const Int2 access = grid.accessCell(rack.x, rack.z);
        if (access.x < 0 || access.z < 0) {
            ++missingAccess;
            continue;
        }
        if (!grid.isDrivable(access.x, access.z)) {
            ++badAccess;
        }
    }
    expect(missingAccess == 0, "every rack cell has an access cell");
    expect(badAccess == 0, "every access cell is drivable");
    expect(grid.hasAccess(1, 2), "hasAccess reports a reachable rack");
    expect(!grid.hasAccess(0, 2), "hasAccess is false for a non-rack cell");

    expect(grid.accessCell(1, 2) == Int2{0, 2}, "left aisle is preferred for (1,2)");
    expect(grid.accessCell(2, 2) == Int2{3, 2}, "right aisle is preferred for (2,2)");

    for (const Int2& rack : grid.rackCells()) {
        for (int level = 0; level < grid.levels(); ++level) {
            const Slot& slot = grid.slot(rack.x, rack.z, level);
            if (slot.occupied) {
                expect(slot.variant <= 2, "occupied slot has a valid carton variant");
            }
            const Vec3 center = grid.slotCenter(rack.x, rack.z, level);
            const float expectedY =
                grid.shelfHeight(level) + 0.5f * cfg::kBoxSize[1];
            if (center.y < expectedY - 1.0e-5f || center.y > expectedY + 1.0e-5f) {
                expect(false, "slot centre sits on its shelf");
                break;
            }
        }
    }

    if (failures == 0) {
        std::printf("grid: all checks passed (%d/%d slots occupied)\n",
                    occupied, grid.totalSlotCount());
        return 0;
    }

    std::fprintf(stderr, "grid: %d check(s) failed\n", failures);
    return 1;
}
