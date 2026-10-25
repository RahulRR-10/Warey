// tests/test_charging_whatif.cpp
// Unit test suite for Phase 15:
// - Charging state machine, battery levels and charger routing
// - Low-battery task rejection and task abort
// - Failure injection and A* rerouting around broken robots
// - What-if runtime addition and removal of robots
// - Sim speed and pause clock verification

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

#include "config.h"
#include "sim/grid.h"
#include "sim/pathfinding.h"
#include "sim/reservation.h"
#include "sim/robot.h"
#include "sim/tasks.h"
#include "sim/traffic.h"
#include "sim/fixed_timestep.h"

namespace {

void testChargingStateMachine() {
    std::printf("[test] testChargingStateMachine...\n");
    Grid grid;
    grid.generate();

    ReservationManager reservations;
    reservations.reset(grid);

    std::vector<Robot> robots;
    robots.resize(2);

    // Robot 1 starts near chargers at (1, 1) with low battery
    initRobot(robots[0], 1, Int2{1, 1}, grid, 0.0f);
    robots[0].battery = 0.15f;
    reservations.seed(robots[0].id, robots[0].cell);

    // Robot 2 occupies charger 0 at (0, 0)
    initRobot(robots[1], 2, Int2{0, 0}, grid, 0.0f);
    robots[1].state = RobotState::Charging;
    reservations.seed(robots[1].id, robots[1].cell);

    // findNearestFreeCharger should skip occupied charger at (0, 0) and find another (e.g. (2, 0))
    const Int2 freeCharger = findNearestFreeCharger(robots[0], grid, robots, &reservations);
    assert(freeCharger.x >= 0 && freeCharger.z >= 0);
    assert(!(freeCharger.x == 0 && freeCharger.z == 0));
    assert(grid.cellAt(freeCharger.x, freeCharger.z) == Cell::Charger);
    std::printf("  -> free charger selected at (%d,%d)\n", freeCharger.x, freeCharger.z);

    // Dispatch robot 0 to that charger
    bool ok = sendRobotToCharger(robots[0], grid, freeCharger, &reservations);
    assert(ok);
    (void)ok;
    assert(robots[0].state == RobotState::ToCharger);
    assert(!robots[0].path.empty());
    assert(robots[0].path.back() == freeCharger);

    // Simulate robot driving to charger
    int steps = 0;
    while (robots[0].state == RobotState::ToCharger && steps < 500) {
        updateRobot(robots[0], grid, 0.05f, &reservations);
        ++steps;
    }
    assert(robots[0].state == RobotState::Charging);
    assert(robots[0].cell == freeCharger);
    std::printf("  -> robot reached charger in %d steps; state = Charging\n", steps);

    // Simulate charging from ~15% up to 90%
    float startBat = robots[0].battery;
    assert(startBat < cfg::kRobotLowBatteryThreshold);
    (void)startBat;

    // Advance 5 seconds: battery should increase by ~0.35 (5s * 0.07/s)
    updateRobot(robots[0], grid, 5.0f, &reservations);
    assert(robots[0].battery > startBat + 0.30f);
    assert(robots[0].state == RobotState::Charging);

    // Advance enough time to reach 90%
    updateRobot(robots[0], grid, 12.0f, &reservations);
    assert(robots[0].battery >= cfg::kRobotChargedThreshold);
    assert(robots[0].state == RobotState::Idle);
    std::printf("  -> charged to %.1f%%; successfully returned to Idle state\n", robots[0].battery * 100.0f);

    std::printf("  PASS\n");
}

void testLowBatteryTaskRejection() {
    std::printf("[test] testLowBatteryTaskRejection...\n");
    Grid grid;
    grid.generate();

    ReservationManager reservations;
    reservations.reset(grid);

    std::vector<Robot> robots;
    robots.resize(1);
    initRobot(robots[0], 1, Int2{16, 8}, grid, 0.0f);
    reservations.seed(robots[0].id, robots[0].cell);

    TaskQueue tasks;
    // Find an occupied rack slot
    Int2 rackCell{-1, -1};
    for (const Int2& rc : grid.rackCells()) {
        if (grid.hasAccess(rc.x, rc.z)) {
            rackCell = rc;
            break;
        }
    }
    assert(rackCell.x >= 0);

    const int taskId = tasks.enqueueSpecificPick(grid, rackCell, 1, 0.0, true);
    assert(taskId > 0);
    (void)taskId;

    // When battery is below 20%, dispatcher MUST NOT assign task to robot
    robots[0].battery = 0.18f;
    tasks.update(1.0, 0.016, grid, robots, &reservations);
    assert(robots[0].taskId == -1);
    assert(robots[0].state == RobotState::Idle);
    assert(tasks.pendingCount() == 1);
    std::printf("  -> verified low battery robot (18%%) was NOT assigned task\n");

    // When battery is charged above 20%, dispatcher CAN assign task
    robots[0].battery = 0.90f;
    tasks.update(2.0, 0.016, grid, robots, &reservations);
    assert(robots[0].taskId == taskId);
    assert(robots[0].state == RobotState::ToRack);
    assert(tasks.pendingCount() == 0);
    std::printf("  -> verified charged robot (90%%) accepted task assignment\n");

    std::printf("  PASS\n");
}

void testFailureInjectionAndRerouting() {
    std::printf("[test] testFailureInjectionAndRerouting...\n");
    Grid grid;
    grid.generate();

    ReservationManager reservations;
    reservations.reset(grid);

    // Robot 1 at aisle cell (16, 5)
    Robot r1;
    initRobot(r1, 1, Int2{16, 5}, grid, 0.0f);
    reservations.seed(r1.id, r1.cell);

    // Robot 2 wants to route from (16, 7) to (16, 3) (directly through cell (16, 5))
    const Int2 start{16, 7};
    const Int2 goal{16, 3};

    // Before r1 is broken, baseline path without obstacles passes through (16, 5)
    std::vector<Int2> emptyBlocked;
    PathResult direct = findRobotPath(grid, start, goal, emptyBlocked);
    assert(direct.found);
    bool passesThroughR1 = false;
    for (const Int2& c : direct.cells) {
        if (c == r1.cell) passesThroughR1 = true;
    }
    assert(passesThroughR1);
    std::printf("  -> unblocked route passes through (16, 5), cost = %d\n", direct.cost);

    // Simulate failure injection (key B): break robot 1
    r1.state = RobotState::Broken;
    r1.speed = 0.0f;
    reservations.releaseAllExcept(r1.id, r1.cell);
    reservations.setStationary(r1.id, r1.cell, true);

    // Robot 2 plans route with reservations
    const std::vector<Int2> blocked = reservations.blockedCellsFor(2);
    // (16, 5) must be included in blocked cells
    bool cellIsBlocked = false;
    for (const Int2& b : blocked) {
        if (b == r1.cell) cellIsBlocked = true;
    }
    assert(cellIsBlocked);

    // Robot 2 computes detour path around broken robot
    PathResult detour = findRobotPath(grid, start, goal, blocked);
    assert(detour.found);
    for (const Int2& cellInRoute : detour.cells) {
        assert(!(cellInRoute == r1.cell)); // must NOT pass through broken robot's cell
        (void)cellInRoute;
    }
    std::printf("  -> detour around broken robot found! Cost = %d, avoids (16, 5)\n", detour.cost);

    // Repair robot 1: cell lock returns to normal
    r1.state = RobotState::Idle;
    reservations.setStationary(r1.id, r1.cell, false);
    const std::vector<Int2> repairedBlocked = reservations.blockedCellsFor(2);
    bool cellStillBlocked = false;
    for (const Int2& b : repairedBlocked) {
        if (b == r1.cell) cellStillBlocked = true;
    }
    assert(!cellStillBlocked);
    std::printf("  -> robot repaired; stationary obstacle cleared\n");

    std::printf("  PASS\n");
}

void testWhatIfFleetScaling() {
    std::printf("[test] testWhatIfFleetScaling...\n");
    Grid grid;
    grid.generate();

    ReservationManager reservations;
    reservations.reset(grid);

    std::vector<Robot> robots;
    robots.resize(4);
    for (int i = 0; i < 4; ++i) {
        initRobot(robots[i], i + 1, Int2{cfg::kParkingCells[i][0], cfg::kParkingCells[i][1]}, grid, 0.0f);
        reservations.seed(robots[i].id, robots[i].cell);
    }
    assert(robots.size() == 4);

    // Add a 5th robot dynamically
    const Int2 spawnCell{cfg::kParkingCells[4][0], cfg::kParkingCells[4][1]};
    assert(reservations.owner(spawnCell) == -1);

    Robot r5;
    initRobot(r5, 5, spawnCell, grid, 0.0f);
    r5.battery = 0.95f;
    bool locked = reservations.tryLock(r5.id, spawnCell, true);
    assert(locked);
    (void)locked;
    robots.push_back(r5);
    assert(robots.size() == 5);
    std::printf("  -> 5th robot added dynamically; reservation locked\n");

    // Remove idle robot 5
    assert(robots.back().state == RobotState::Idle);
    reservations.releaseAll(robots.back().id);
    robots.pop_back();
    assert(robots.size() == 4);
    assert(reservations.owner(spawnCell) == -1);
    std::printf("  -> idle robot removed dynamically; reservation released\n");

    std::printf("  PASS\n");
}

void testSimSpeedAndPause() {
    std::printf("[test] testSimSpeedAndPause...\n");
    FixedTimestep clock(cfg::kSimDt, cfg::kMaxFrameDelta, cfg::kMaxSimStepsPerFrame);

    // At 1.0x speed, 0.1 s produces ~6 steps (0.1 / 0.01667)
    int steps1x = clock.advance(0.10);
    assert(steps1x == 6);

    // At 2.0x speed, 0.1 s produces ~12 steps
    int steps2x = clock.advance(0.10 * 2.0);
    assert(steps2x == 12);

    // When paused (0 delta), clock produces 0 steps
    int stepsPaused = clock.advance(0.0);
    assert(stepsPaused == 0);

    std::printf("  -> 1.0x=%d steps, 2.0x=%d steps, paused=%d steps\n", steps1x, steps2x, stepsPaused);
    std::printf("  PASS\n");
}

}  // namespace

int main() {
    std::printf("========================================\n");
    std::printf("Running test_charging_whatif (Phase 15)\n");
    std::printf("========================================\n");

    testChargingStateMachine();
    testLowBatteryTaskRejection();
    testFailureInjectionAndRerouting();
    testWhatIfFleetScaling();
    testSimSpeedAndPause();

    std::printf("\nAll Phase 15 unit tests passed successfully!\n");
    return 0;
}
