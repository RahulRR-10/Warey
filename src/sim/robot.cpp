// sim/robot.cpp
// Phase 6 motion and pick/drop state machine. The movement is deliberately
// cell-centred: the robot rotates in place at corners and only ever translates
// along its current heading, so it cannot slide sideways or teleport.
#include "sim/robot.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "config.h"
#include "sim/pathfinding.h"

namespace {

constexpr float kArrivalEpsilon = 1.0e-4f;

float wrapAngle(float angle) {
    angle = std::fmod(angle + kPi, 2.0f * kPi);
    if (angle < 0.0f) {
        angle += 2.0f * kPi;
    }
    return angle - kPi;
}

float headingTo(Int2 from, Int2 to) {
    return std::atan2(static_cast<float>(to.x - from.x),
                      static_cast<float>(to.z - from.z));
}

bool sameDirection(Int2 a, Int2 b, Int2 c) {
    return (b.x - a.x) == (c.x - b.x) && (b.z - a.z) == (c.z - b.z);
}

// Rotates at the fixed turn rate. The robot may only translate when this
// returns true; otherwise speed is held at zero for the tick.
bool rotateToward(Robot& robot, float target, float dt) {
    const float delta = wrapAngle(target - robot.heading);
    if (std::fabs(delta) <= cfg::kRobotHeadingTolerance) {
        robot.heading = wrapAngle(target);
        return true;
    }

    const float step = cfg::kRobotTurnRate * dt;
    if (std::fabs(delta) <= step) {
        robot.heading = wrapAngle(target);
        return true;
    }

    robot.heading = wrapAngle(robot.heading + std::copysign(step, delta));
    robot.speed = 0.0f;
    return false;
}

// Speed that still permits a stop at the end of the current segment.
float speedForRemaining(float remaining) {
    return std::min(cfg::kRobotMaxSpeed,
                    std::sqrt(2.0f * cfg::kRobotAcceleration *
                              std::max(0.0f, remaining)));
}

bool moveLiftToward(Robot& robot, float target, float dt) {
    const float delta = target - robot.liftHeight;
    if (std::fabs(delta) <= kArrivalEpsilon) {
        robot.liftHeight = target;
        return true;
    }

    const float step = cfg::kRobotLiftSpeed * dt;
    const float movement = std::min(std::fabs(delta), step);
    robot.liftHeight += std::copysign(movement, delta);
    robot.battery = clampf(
        robot.battery - movement * cfg::kRobotBatteryPerLiftMeter, 0.0f, 1.0f);
    return std::fabs(target - robot.liftHeight) <= kArrivalEpsilon;
}

void setPath(Robot& robot, const Grid& grid, const PathResult& result,
             RobotState nextState) {
    robot.path = result.cells;
    robot.pathTurnPoints = result.turnPoints;
    robot.pathIdx = 0;
    robot.cell = result.cells.front();
    robot.nextCell = result.cells.size() > 1 ? result.cells[1] : result.cells.front();
    robot.pos = grid.cellCenter(robot.cell.x, robot.cell.z);
    robot.pos.y = 0.0f;
    robot.speed = 0.0f;
    robot.state = nextState;
    robot.stateTimer = 0.0f;
}

// Returns true when the current path has been completed. At a straight cell
// boundary the robot keeps its speed and continues into the next segment; at a
// corner or the goal it stops exactly on the cell centre.
bool updateDrive(Robot& robot, const Grid& grid, float dt) {
    if (robot.path.empty() || robot.pathIdx + 1 >= robot.path.size()) {
        robot.speed = 0.0f;
        return true;
    }

    const Int2 current = robot.path[robot.pathIdx];
    const Int2 next = robot.path[robot.pathIdx + 1];
    robot.cell = current;
    robot.nextCell = next;

    const float targetHeading = headingTo(current, next);
    robot.targetHeading = targetHeading;
    if (!rotateToward(robot, targetHeading, dt)) {
        return false;
    }

    const Vec3 currentCenter = grid.cellCenter(current.x, current.z);
    const float travelled = clampf(
        length(robot.pos - currentCenter), 0.0f, cfg::kCellSize);
    const float remaining = std::max(0.0f, cfg::kCellSize - travelled);

    const bool goalSegment = robot.pathIdx + 2 >= robot.path.size();
    const bool turnAtEnd =
        !goalSegment && !sameDirection(current, next, robot.path[robot.pathIdx + 2]);

    const float targetSpeed =
        (goalSegment || turnAtEnd) ? speedForRemaining(remaining)
                                   : cfg::kRobotMaxSpeed;

    if (robot.speed < targetSpeed) {
        robot.speed = std::min(targetSpeed,
                               robot.speed + cfg::kRobotAcceleration * dt);
    } else {
        robot.speed = std::max(targetSpeed,
                               robot.speed - cfg::kRobotAcceleration * dt);
    }
    robot.speed = std::max(0.0f, robot.speed);

    const float step = robot.speed * dt;
    if (step >= remaining - kArrivalEpsilon) {
        const float movement = remaining;
        robot.pos = grid.cellCenter(next.x, next.z);
        robot.pos.y = 0.0f;
        robot.wheelAngle = std::fmod(
            robot.wheelAngle + movement / cfg::kRobotWheelRadius, 2.0f * kPi);
        robot.battery = clampf(
            robot.battery - movement * cfg::kRobotBatteryPerMeter, 0.0f, 1.0f);

        ++robot.pathIdx;
        robot.cell = next;

        if (goalSegment || turnAtEnd) {
            robot.speed = 0.0f;
        }
        if (robot.pathIdx + 1 >= robot.path.size()) {
            robot.speed = 0.0f;
            return true;
        }
        return false;
    }

    const Int2 delta{next.x - current.x, next.z - current.z};
    const Vec3 direction{static_cast<float>(delta.x), 0.0f,
                         static_cast<float>(delta.z)};
    robot.pos += direction * step;
    robot.pos.y = 0.0f;
    robot.wheelAngle = std::fmod(
        robot.wheelAngle + step / cfg::kRobotWheelRadius, 2.0f * kPi);
    robot.battery = clampf(
        robot.battery - step * cfg::kRobotBatteryPerMeter, 0.0f, 1.0f);
    return false;
}

RobotEvent failedEvent(const Robot& robot, RobotEventType type = RobotEventType::Failed) {
    RobotEvent event;
    event.type = type;
    event.robotId = robot.id;
    event.taskId = robot.taskId;
    event.rackCell = robot.taskRackCell;
    event.rackLevel = robot.taskRackLevel;
    event.bayCell = robot.taskBayDropCell;
    return event;
}

void clearTask(Robot& robot) {
    robot.taskId = -1;
    robot.taskRackCell = Int2{-1, -1};
    robot.taskRackLevel = -1;
    robot.taskAccessCell = Int2{-1, -1};
    robot.taskBayAccessCell = Int2{-1, -1};
    robot.taskBayDropCell = Int2{-1, -1};
    robot.state = RobotState::Idle;
    robot.speed = 0.0f;
    robot.stateTimer = 0.0f;
}

}  // namespace

void initRobot(Robot& robot, int id, Int2 cell, const Grid& grid, float heading) {
    robot = Robot{};
    robot.id = id;
    robot.cell = cell;
    robot.nextCell = cell;
    robot.pos = grid.cellCenter(cell.x, cell.z);
    robot.pos.y = 0.0f;
    robot.heading = wrapAngle(heading);
    robot.targetHeading = robot.heading;
    robot.liftHeight = cfg::kRobotLiftMin;
    robot.targetLift = cfg::kRobotLiftMin;
    robot.battery = cfg::kRobotInitialBattery;
    robot.state = RobotState::Idle;
}

bool assignPickTask(Robot& robot,
                    const Grid& grid,
                    int taskId,
                    Int2 rackCell,
                    int level,
                    Int2 accessCell,
                    Int2 bayAccessCell,
                    Int2 bayDropCell) {
    if (robot.state != RobotState::Idle || robot.taskId >= 0 || robot.carrying) {
        return false;
    }
    if (!grid.isRack(rackCell.x, rackCell.z) || level < 0 ||
        level >= grid.levels() || !grid.isDrivable(accessCell.x, accessCell.z) ||
        !grid.isDrivable(bayAccessCell.x, bayAccessCell.z) ||
        !grid.isDrivable(bayDropCell.x, bayDropCell.z)) {
        return false;
    }

    const PathResult toRack = findPath(grid, robot.cell, accessCell);
    if (toRack.empty()) {
        return false;
    }

    robot.taskId = taskId;
    robot.taskRackCell = rackCell;
    robot.taskRackLevel = level;
    robot.taskAccessCell = accessCell;
    robot.taskBayAccessCell = bayAccessCell;
    robot.taskBayDropCell = bayDropCell;
    robot.targetLift = std::max(grid.shelfHeight(level), cfg::kRobotLiftMin);
    setPath(robot, grid, toRack, RobotState::ToRack);
    return true;
}

RobotEvent updateRobot(Robot& robot, const Grid& grid, float dt) {
    RobotEvent event;

    robot.beaconAngle = std::fmod(
        robot.beaconAngle + cfg::kRobotBeaconSpeed * dt, 2.0f * kPi);
    robot.battery = clampf(robot.battery, 0.0f, 1.0f);

    switch (robot.state) {
        case RobotState::Idle:
            robot.speed = 0.0f;
            break;

        case RobotState::ToRack:
            if (updateDrive(robot, grid, dt)) {
                robot.state = RobotState::Align;
                robot.speed = 0.0f;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::Align: {
            const float target = headingTo(robot.taskAccessCell, robot.taskRackCell);
            robot.targetHeading = target;
            if (rotateToward(robot, target, dt)) {
                robot.state = RobotState::LiftUp;
                robot.stateTimer = 0.0f;
            }
            break;
        }

        case RobotState::LiftUp:
            if (moveLiftToward(robot, robot.targetLift, dt)) {
                robot.state = RobotState::Pick;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::Pick:
            robot.stateTimer += dt;
            if (robot.stateTimer >= cfg::kRobotPickSeconds) {
                const Slot& slot =
                    grid.slot(robot.taskRackCell.x, robot.taskRackCell.z,
                              robot.taskRackLevel);
                if (!slot.occupied) {
                    event = failedEvent(robot);
                    clearTask(robot);
                    break;
                }

                event.type = RobotEventType::Picked;
                event.robotId = robot.id;
                event.taskId = robot.taskId;
                event.rackCell = robot.taskRackCell;
                event.rackLevel = robot.taskRackLevel;
                event.variant = slot.variant;

                robot.carrying = true;
                robot.carriedVariant = slot.variant;
                robot.state = RobotState::LiftDown;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::LiftDown:
            if (moveLiftToward(robot, cfg::kRobotLiftMin, dt)) {
                const PathResult toBay =
                    findPath(grid, robot.cell, robot.taskBayAccessCell);
                if (toBay.empty()) {
                    event = failedEvent(robot);
                    robot.carrying = false;
                    clearTask(robot);
                } else {
                    setPath(robot, grid, toBay, RobotState::ToBay);
                }
            }
            break;

        case RobotState::ToBay:
            if (updateDrive(robot, grid, dt)) {
                robot.state = RobotState::Drop;
                robot.speed = 0.0f;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::Drop: {
            const float target = headingTo(robot.taskBayAccessCell, robot.taskBayDropCell);
            robot.targetHeading = target;
            if (rotateToward(robot, target, dt)) {
                robot.stateTimer += dt;
                if (robot.stateTimer >= cfg::kRobotDropSeconds) {
                    event.type = RobotEventType::Dropped;
                    event.robotId = robot.id;
                    event.taskId = robot.taskId;
                    event.rackCell = robot.taskRackCell;
                    event.rackLevel = robot.taskRackLevel;
                    event.variant = robot.carriedVariant;
                    event.bayCell = robot.taskBayDropCell;

                    robot.carrying = false;
                    clearTask(robot);
                }
            }
            break;
        }

        case RobotState::ToCharger:
        case RobotState::Charging:
        case RobotState::Broken:
        case RobotState::Waiting:
            robot.speed = 0.0f;
            break;
    }

    return event;
}
