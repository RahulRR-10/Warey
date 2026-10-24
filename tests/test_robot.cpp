// tests/test_robot.cpp
// Phase 6 checks: a complete pick/drop task, continuous non-sliding motion,
// inventory transfer, battery/wheel bookkeeping and fixed-timestep equivalence
// at different render frame rates. No GL context is required.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "config.h"
#include "sim/fixed_timestep.h"
#include "sim/grid.h"
#include "sim/robot.h"

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

struct SlotRef {
    Int2 cell{};
    int level = -1;
};

bool findPickSlot(const Grid& grid, SlotRef& out) {
    for (const Int2& rack : grid.rackCells()) {
        for (int level = cfg::kRobotMinPickLevel; level < grid.levels(); ++level) {
            if (grid.slot(rack.x, rack.z, level).occupied) {
                out.cell = rack;
                out.level = level;
                return true;
            }
        }
    }
    return false;
}

struct RunResult {
    int ticks = 0;
    int picked = 0;
    int dropped = 0;
    int failed = 0;
    float maxLift = 0.0f;
    bool slotEmpty = false;
    bool finalIdle = false;
};

RunResult runTask(int frameRate, bool checkMotion) {
    Grid grid;
    grid.generate();

    Robot robot;
    initRobot(robot, 1, Int2{cfg::kRobotSpawnX, cfg::kRobotSpawnZ}, grid);

    SlotRef slot;
    if (!findPickSlot(grid, slot)) {
        std::fprintf(stderr, "FAIL: no occupied pickable slot\n");
        ++failures;
        return {};
    }

    const Int2 access = grid.accessCell(slot.cell.x, slot.cell.z);
    const Int2 bayAccess{cfg::kRobotBayAccessX, cfg::kRobotBayAccessZ};
    const Int2 bayDrop{cfg::kRobotBayDropX, cfg::kRobotBayDropZ};
    if (!assignPickTask(robot, grid, 7, slot.cell, slot.level, access,
                        bayAccess, bayDrop)) {
        std::fprintf(stderr, "FAIL: could not assign test task\n");
        ++failures;
        return {};
    }

    RunResult result;
    const float dt = static_cast<float>(cfg::kSimDt);
    const float initialBattery = robot.battery;

    auto handleEvent = [&](const RobotEvent& event) {
        if (event.type == RobotEventType::Picked) {
            expect(event.taskId == 7, "pick event carries task id");
            expect(event.rackCell == slot.cell, "pick event carries rack cell");
            expect(event.rackLevel == slot.level, "pick event carries rack level");
            expect(grid.slot(slot.cell.x, slot.cell.z, slot.level).occupied,
                   "slot is occupied until the pick event is handled");
            grid.slot(slot.cell.x, slot.cell.z, slot.level).occupied = false;
            ++result.picked;
        } else if (event.type == RobotEventType::Dropped) {
            expect(event.taskId == 7, "drop event carries task id");
            expect(event.bayCell == bayDrop, "drop event carries bay cell");
            ++result.dropped;
        } else if (event.type == RobotEventType::Failed) {
            ++result.failed;
        }
    };

    Vec3 previousPos = robot.pos;
    if (frameRate <= 0) {
        // Direct fixed ticks: used for the detailed motion checks.
        const int maxTicks = static_cast<int>(180.0 / cfg::kSimDt);
        for (int tick = 0; tick < maxTicks; ++tick) {
            const RobotEvent event = updateRobot(robot, grid, dt);
            handleEvent(event);
            ++result.ticks;
            result.maxLift = std::max(result.maxLift, robot.liftHeight);

            if (checkMotion) {
                const Vec3 delta = robot.pos - previousPos;
                const float distance = length(delta);
                if (distance > 1.0e-5f) {
                    expect(distance <= cfg::kRobotMaxSpeed * dt + 1.0e-4f,
                           "robot never moves faster than max speed in one tick");
                    const Vec3 forward{std::sin(robot.heading), 0.0f,
                                       std::cos(robot.heading)};
                    const float alignment =
                        (delta.x * forward.x + delta.z * forward.z) / distance;
                    expect(alignment > 0.98f,
                           "translation follows heading (no sideways sliding)");
                }
            }
            previousPos = robot.pos;

            if (event.type == RobotEventType::Dropped) {
                break;
            }
        }
    } else {
        // Variable render frames feeding the fixed-step clock. This is the
        // same path the application uses at 30/144 FPS.
        FixedTimestep clock(cfg::kSimDt, cfg::kMaxFrameDelta,
                            cfg::kMaxSimStepsPerFrame);
        const int maxFrames = frameRate * 180;
        for (int frame = 0; frame < maxFrames; ++frame) {
            const int steps = clock.advance(1.0 / static_cast<double>(frameRate));
            for (int step = 0; step < steps; ++step) {
                const RobotEvent event = updateRobot(robot, grid, dt);
                handleEvent(event);
                ++result.ticks;
                result.maxLift = std::max(result.maxLift, robot.liftHeight);
                if (event.type == RobotEventType::Dropped) {
                    frame = maxFrames;
                    break;
                }
            }
        }
    }

    result.slotEmpty = !grid.slot(slot.cell.x, slot.cell.z, slot.level).occupied;
    result.finalIdle = robot.state == RobotState::Idle;
    expect(robot.cell == bayAccess, "robot stops at the bay access cell");
    expect(robot.taskId == -1, "task id is cleared after drop");
    expect(!robot.carrying, "robot is not carrying after drop");
    expect(robot.wheelAngle > 0.0f, "wheel angle advances while driving");
    expect(robot.beaconAngle > 0.0f, "beacon angle advances every tick");
    expect(robot.battery < initialBattery, "battery drains during the task");
    expect(result.maxLift >= robot.targetLift - 1.0e-3f,
           "lift reaches the commanded shelf height");
    return result;
}

}  // namespace

int main() {
    const RunResult direct = runTask(0, true);
    expect(direct.picked == 1, "one pick event");
    expect(direct.dropped == 1, "one drop event");
    expect(direct.failed == 0, "no failed events");
    expect(direct.slotEmpty, "rack slot is empty after the pick");
    expect(direct.finalIdle, "robot returns to idle after drop");

    // The same simulation fed by 30 and 144 FPS render loops must complete on
    // the same fixed simulation tick (allow one tick for the final frame).
    const RunResult fps30 = runTask(30, false);
    const RunResult fps144 = runTask(144, false);
    expect(fps30.dropped == 1, "30 FPS run completes");
    expect(fps144.dropped == 1, "144 FPS run completes");
    expect(std::abs(fps30.ticks - fps144.ticks) <= 1,
           "task completion tick is independent of render frame rate");

    if (failures != 0) {
        std::fprintf(stderr, "robot tests: %d failure(s)\n", failures);
        return 1;
    }

    std::printf("robot tests: PASS (task %d ticks at 30 FPS, %d ticks at 144 FPS)\n",
                fps30.ticks, fps144.ticks);
    return 0;
}
