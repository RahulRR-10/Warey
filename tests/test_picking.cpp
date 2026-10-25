// tests/test_picking.cpp
// Headless unit tests for Phase 12 mouse picking and specific task dispatching.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include <vector>

#include "config.h"
#include "picking.h"
#include "sim/grid.h"
#include "sim/tasks.h"

namespace {

void testIdEncodingRoundTrip() {
    static const std::uint32_t testIds[] = {
        0, 1, 2, 42, 255, 256, 1000, 10000, 10005, 0x00FFFFFF
    };

    for (std::uint32_t id : testIds) {
        std::uint8_t r = 0, g = 0, b = 0;
        Picker::encodeId(id, r, g, b);
        const std::uint32_t decoded = Picker::decodeId(r, g, b);
        assert(decoded == id && "Picker ID encoding/decoding mismatch!");
    }
    std::printf("[test_picking] ID encoding and decoding round-trip verified\n");
}

void testSlotIdMapping() {
    const int width = cfg::kGridWidth;
    const int levels = cfg::kRackLevels;

    // Test a sample of (x, z, level) coordinates
    for (int z = 0; z < cfg::kGridHeight; ++z) {
        for (int x = 0; x < cfg::kGridWidth; ++x) {
            for (int lvl = 0; lvl < levels; ++lvl) {
                const std::uint32_t id = Picker::slotToId(x, z, lvl, width, levels);
                assert(id >= 1 && id < 10000);

                Int2 outCell{-1, -1};
                int outLvl = -1;
                const bool ok = Picker::idToSlot(id, width, levels, outCell, outLvl);
                assert(ok);
                assert(outCell.x == x);
                assert(outCell.z == z);
                assert(outLvl == lvl);
            }
        }
    }
    std::printf("[test_picking] slot coordinate to ID mapping and decoding verified across all cells\n");
}

void testRobotIdMapping() {
    for (int i = 0; i < 20; ++i) {
        const std::uint32_t id = Picker::robotToId(i);
        assert(id >= 10000);

        int outRobot = -1;
        const bool ok = Picker::idToRobot(id, 20, outRobot);
        assert(ok);
        assert(outRobot == i);
    }

    int dummy = -1;
    // Boundary check: robot ID out of range
    assert(!Picker::idToRobot(9999, 20, dummy));
    assert(!Picker::idToRobot(10020, 20, dummy));

    std::printf("[test_picking] robot index to ID mapping and decoding verified\n");
}

void testSpecificSlotPickingTask() {
    Grid grid;
    grid.generate();

    TaskQueue queue;
    queue.reset(1234, 0.0);

    // Find an occupied pickable slot
    Int2 targetRack{-1, -1};
    int targetLevel = -1;
    for (const Int2& rack : grid.rackCells()) {
        for (int lvl = cfg::kRobotMinPickLevel; lvl < grid.levels(); ++lvl) {
            const Slot& s = grid.slot(rack.x, rack.z, lvl);
            if (s.occupied && !s.reserved) {
                targetRack = rack;
                targetLevel = lvl;
                break;
            }
        }
        if (targetRack.x >= 0) break;
    }

    assert(targetRack.x >= 0 && "Must have at least one occupied pickable slot");

    // First pick must succeed
    const int taskId = queue.enqueueSpecificPick(grid, targetRack, targetLevel, 1.0, true);
    assert(taskId > 0);
    assert(grid.slot(targetRack.x, targetRack.z, targetLevel).reserved);
    assert(queue.pendingCount() == 1);

    // Second pick on the same reserved slot must be rejected
    const int dupId = queue.enqueueSpecificPick(grid, targetRack, targetLevel, 2.0, true);
    assert(dupId == -1);

    // Pick on an aisle (non-rack) must be rejected
    const int aisleId = queue.enqueueSpecificPick(grid, Int2{0, 0}, 1, 3.0, true);
    assert(aisleId == -1);

    // Pick out of bounds must be rejected
    const int oobId = queue.enqueueSpecificPick(grid, Int2{-1, 5}, 1, 4.0, true);
    assert(oobId == -1);

    std::printf("[test_picking] enqueueSpecificPick dispatch, reservation and validation verified\n");
}

}  // namespace

int main() {
    testIdEncodingRoundTrip();
    testSlotIdMapping();
    testRobotIdMapping();
    testSpecificSlotPickingTask();

    std::printf("test_picking: ALL PASS\n");
    return 0;
}
