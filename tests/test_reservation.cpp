// tests/test_reservation.cpp
// Phase 8 checks: cell ownership map, mutual exclusion, route planning with
// one-way vertical aisles and zero-overlap multi-robot headless simulation.
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "config.h"
#include "sim/grid.h"
#include "sim/pathfinding.h"
#include "sim/reservation.h"
#include "sim/robot.h"
#include "sim/tasks.h"

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

void testReservationManager() {
    Grid grid;
    grid.generate();

    ReservationManager res;
    res.reset(grid);

    // Initial state: no cells are owned.
    expect(res.owner(Int2{0, 0}) == -1, "unlocked cell has no owner");
    expect(!res.hasLock(1, Int2{0, 0}), "robot 1 does not have lock initially");

    // Robot 1 seeds/locks cell (0, 0).
    res.seed(1, Int2{0, 0});
    expect(res.hasLock(1, Int2{0, 0}), "robot 1 has lock on seeded cell");
    expect(res.owner(Int2{0, 0}) == 1, "cell (0,0) is owned by robot 1");
    expect(!res.lockedByOther(Int2{0, 0}, 1), "cell is not locked by other for robot 1");
    expect(res.lockedByOther(Int2{0, 0}, 2), "cell is locked by other for robot 2");

    // Robot 2 cannot lock cell (0, 0).
    expect(!res.tryLock(2, Int2{0, 0}), "robot 2 cannot lock cell owned by robot 1");

    // Robot 2 can lock cell (1, 0).
    expect(res.tryLock(2, Int2{1, 0}), "robot 2 can lock free cell (1,0)");
    expect(res.owner(Int2{1, 0}) == 2, "cell (1,0) is owned by robot 2");

    // Robot 1 can lock a free cell (0, 1).
    expect(res.tryLock(1, Int2{0, 1}), "robot 1 locks cell (0,1)");

    // releaseAllExcept keeps the specified cell and releases others.
    res.releaseAllExcept(1, Int2{0, 1});
    expect(!res.hasLock(1, Int2{0, 0}), "robot 1 released cell (0,0)");
    expect(res.hasLock(1, Int2{0, 1}), "robot 1 kept lock on cell (0,1)");

    // Now robot 2 can lock cell (0, 0).
    expect(res.tryLock(2, Int2{0, 0}), "robot 2 can now lock released cell (0,0)");

    // blockedCellsFor lists other robots' cells.
    const std::vector<Int2> blockedFor1 = res.blockedCellsFor(1);
    expect(blockedFor1.size() == 2, "blocked for robot 1 contains robot 2's cells");
    bool found00 = false;
    bool found10 = false;
    for (const Int2& c : blockedFor1) {
        if (c == Int2{0, 0}) found00 = true;
        if (c == Int2{1, 0}) found10 = true;
    }
    expect(found00 && found10, "blocked cells match expected robot 2 locations");

    // Out-of-bounds safety.
    expect(!res.tryLock(1, Int2{-1, 0}), "out of bounds lock fails safely");
    expect(!res.tryLock(1, Int2{99, 99}), "out of bounds lock fails safely");
}

void testOneWayAisles() {
    Grid grid;
    grid.generate();

    // In northbound lane (x=1), going south (from z=2 to z=3) is forbidden.
    const PathResult southInNorthLane =
        findPath(grid, Int2{1, 2}, Int2{1, 5}, {}, true);
    // Path should detour or use horizontal moves, never moving down x=1 directly.
    if (southInNorthLane.found) {
        for (std::size_t i = 1; i < southInNorthLane.cells.size(); ++i) {
            const Int2 from = southInNorthLane.cells[i - 1];
            const Int2 to = southInNorthLane.cells[i];
            if (from.x == 1 && to.x == 1) {
                expect(to.z <= from.z, "lane 1 only permits northbound moves");
            }
        }
    }

    // In southbound lane (x=0), going south (from z=2 to z=5) is permitted directly.
    const PathResult southInSouthLane =
        findPath(grid, Int2{0, 2}, Int2{0, 5}, {}, true);
    expect(southInSouthLane.found, "southbound lane permits downward route");
    for (std::size_t i = 1; i < southInSouthLane.cells.size(); ++i) {
        const Int2 from = southInSouthLane.cells[i - 1];
        const Int2 to = southInSouthLane.cells[i];
        if (from.x == 0 && to.x == 0) {
            expect(to.z >= from.z, "lane 0 only permits southbound moves");
        }
    }
}

void testMultiRobotNoOverlap() {
    Grid grid;
    grid.generate();

    ReservationManager res;
    res.reset(grid);

    std::vector<Robot> robots;
    const int count = cfg::kStressRobotCount;
    for (int i = 0; i < count; ++i) {
        Robot robot;
        const Int2 cell{cfg::kParkingCells[i][0], cfg::kParkingCells[i][1]};
        initRobot(robot, i + 1, cell, grid);
        robot.homeCell = cell;
        res.seed(robot.id, robot.cell);
        robots.push_back(robot);
    }

    TaskQueue queue;
    queue.reset(cfg::kTaskRandomSeed, 0.0);
    queue.setAutoRate(2.0);
    queue.setAutoEnabled(true);

    const float dt = static_cast<float>(cfg::kSimDt);
    double now = 0.0;

    auto handleEvent = [&](const RobotEvent& event) {
        if (event.type == RobotEventType::Picked) {
            queue.onPicked(event.taskId, grid, now);
        } else if (event.type == RobotEventType::Dropped) {
            queue.onCompleted(event.taskId, now);
        } else if (event.type == RobotEventType::Failed) {
            queue.onFailed(event.taskId, grid, now);
        }
    };

    // Run 600 ticks (10.0 seconds) and assert zero overlaps at every single tick.
    for (int tick = 0; tick < 600; ++tick) {
        now += dt;
        for (Robot& robot : robots) {
            const RobotEvent event = updateRobot(robot, grid, dt, &res);
            handleEvent(event);
        }
        queue.update(now, dt, grid, robots, &res);

        // Assert no two robots occupy the same cell.
        for (std::size_t a = 0; a < robots.size(); ++a) {
            expect(res.owner(robots[a].cell) == robots[a].id,
                   "robot owns its current cell in reservation manager");
            for (std::size_t b = a + 1; b < robots.size(); ++b) {
                if (robots[a].cell == robots[b].cell) {
                    std::fprintf(stderr,
                                 "FAIL: robots #%d and #%d overlap at (%d,%d) at tick %d\n",
                                 robots[a].id, robots[b].id, robots[a].cell.x,
                                 robots[a].cell.z, tick);
                    ++failures;
                }
            }
        }
    }

    expect(queue.failedCount() == 0, "no tasks failed during multi-robot simulation");
    std::printf("[sim] multi-robot 600 ticks: 0 overlaps, 0 failures, done=%d\n",
                queue.doneCount());
}

}  // namespace

int main() {
    testReservationManager();
    testOneWayAisles();
    testMultiRobotNoOverlap();

    if (failures != 0) {
        std::fprintf(stderr, "reservation_test: %d failure(s)\n", failures);
        return 1;
    }
    std::printf("reservation_test: PASS\n");
    return 0;
}
