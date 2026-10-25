// sim/robot.cpp
// Phase 6 motion and pick/drop state machine. The movement is deliberately
// cell-centred: the robot rotates in place at corners and only ever translates
// along its current heading, so it cannot slide sideways or teleport.
#include "sim/robot.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>

#include "config.h"
#include "sim/reservation.h"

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
             RobotState nextState, ReservationManager* reservations) {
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
    robot.waitTimer = 0.0f;
    robot.waiting = false;

    if (reservations != nullptr) {
        reservations->releaseAllExcept(robot.id, robot.cell);
        reservations->tryLock(robot.id, robot.cell);
        if (nextState == RobotState::ToBay && robot.taskBayAccessCell.x >= 0) {
            reservations->tryLock(robot.id, robot.taskBayAccessCell);
        }
    }
}

PathResult combineWithFirstStep(Int2 start, const PathResult& tail) {
    PathResult combined;
    combined.cells.reserve(tail.cells.size() + 1);
    combined.cells.push_back(start);
    combined.cells.insert(combined.cells.end(), tail.cells.begin(),
                          tail.cells.end());
    combined.cost = static_cast<int>(combined.cells.size()) - 1;
    combined.found = true;
    for (std::size_t i = 1; i + 1 < combined.cells.size(); ++i) {
        const Int2 a = combined.cells[i - 1];
        const Int2 b = combined.cells[i];
        const Int2 c = combined.cells[i + 1];
        if ((b.x - a.x) != (c.x - b.x) || (b.z - a.z) != (c.z - b.z)) {
            combined.turnPoints.push_back(b);
        }
    }
    return combined;
}

// Deadlock recovery with escalating strategies:
//   1. Replan around stationary obstacles (cheap, preserves route shape).
//   2. Replan treating ALL other robots as blocked (aggressive avoidance).
//   3. Back up one cell into a free neighbour and replan from there.
//   4. Back up and plan via a completely different corridor.
// The wait timeout is shorter (cfg::kRobotWaitTimeoutSeconds) so robots react
// faster, but they get more replan attempts (cfg::kRobotMaxReplans = 5).
bool tryRecoverFromWait(Robot& robot,
                        const Grid& grid,
                        ReservationManager* reservations) {
    if (reservations == nullptr ||
        robot.waitTimer < cfg::kRobotWaitTimeoutSeconds) {
        return false;
    }

    const Int2 goal = robot.path.empty() ? robot.homeCell : robot.path.back();
    if (goal.x < 0) {
        robot.waitTimer = 0.0f;
        return false;
    }

    std::vector<Int2> blocked = reservations->blockedCellsFor(robot.id);
    if (robot.nextCell.x >= 0 && robot.nextCell != robot.cell) {
        blocked.push_back(robot.nextCell);
    }
    std::vector<Int2> soft = reservations->softCellsFor(robot.id);

    // Strategy 1-2: replan with escalating blocked sets.
    if (robot.replanCount < cfg::kRobotMaxReplans) {
        std::vector<Int2> escalatedBlocked = blocked;

        // After the first few failed replans, also block soft cells
        // (moving robots) so the planner routes around ALL traffic.
        if (robot.replanCount >= 2) {
            escalatedBlocked.insert(escalatedBlocked.end(),
                                     soft.begin(), soft.end());
            soft.clear();  // all are now hard-blocked
        }

        const PathResult alternative =
            findRobotPath(grid, robot.cell, goal, escalatedBlocked, soft);
        if (alternative.found && !alternative.empty()) {
            const RobotState state = robot.state;
            setPath(robot, grid, alternative, state, reservations);
            ++robot.replanCount;
            robot.waitTimer = 0.0f;
            std::printf("[traffic] robot #%d replanned (strategy %d); "
                        "attempt %d/%d\n",
                        robot.id, robot.replanCount <= 2 ? 1 : 2,
                        robot.replanCount, cfg::kRobotMaxReplans);
            std::fflush(stdout);
            return true;
        }

        ++robot.replanCount;
        robot.waitTimer = 0.0f;
        std::printf("[traffic] robot #%d has no alternate route yet "
                    "(attempt %d/%d)\n",
                    robot.id, robot.replanCount, cfg::kRobotMaxReplans);
        std::fflush(stdout);
        return false;
    }

    // Strategy 3-4: back up one cell into a free neighbour, then replan.
    static const Int2 kNeighbours[4] = {
        {0, -1}, {1, 0}, {0, 1}, {-1, 0},
    };

    // Score neighbours: prefer cells further from the blockage.
    struct BackupCandidate {
        Int2 cell;
        int distFromNext;
    };
    std::vector<BackupCandidate> candidates;
    for (const Int2& offset : kNeighbours) {
        const Int2 backup{robot.cell.x + offset.x, robot.cell.z + offset.z};
        if (!grid.isDrivable(backup.x, backup.z) ||
            reservations->lockedByOther(backup, robot.id)) {
            continue;
        }
        const int dist = std::abs(backup.x - robot.nextCell.x) +
                          std::abs(backup.z - robot.nextCell.z);
        candidates.push_back(BackupCandidate{backup, dist});
    }

    // Sort by distance from the contested cell (descending) — move AWAY from
    // the blockage, not toward it.
    std::sort(candidates.begin(), candidates.end(),
              [](const BackupCandidate& a, const BackupCandidate& b) {
                  return a.distFromNext > b.distFromNext;
              });

    for (const auto& candidate : candidates) {
        const Int2 backup = candidate.cell;
        std::vector<Int2> retryBlocked = blocked;
        retryBlocked.push_back(robot.cell);

        const PathResult retry =
            findRobotPath(grid, backup, goal, retryBlocked, soft);
        if (!retry.found || retry.empty()) {
            continue;
        }
        if (!reservations->tryLock(robot.id, backup, false)) {
            continue;
        }

        const RobotState state = robot.state;
        const PathResult combined = combineWithFirstStep(robot.cell, retry);
        setPath(robot, grid, combined, state, reservations);
        reservations->tryLock(robot.id, backup, false);
        robot.replanCount = 0;
        robot.waitTimer = 0.0f;

        std::printf("[traffic] robot #%d backing up to (%d,%d) and "
                    "replanning\n",
                    robot.id, backup.x, backup.z);
        std::fflush(stdout);
        return true;
    }

    // All strategies exhausted this cycle. Reset the timer so the traffic
    // manager and next timeout get another chance.
    robot.waitTimer = 0.0f;
    robot.replanCount = 0;
    std::printf("[traffic] robot #%d blocked; resetting for next cycle\n",
                robot.id);
    std::fflush(stdout);
    return false;
}

// Returns true when the current path has been completed. At a straight cell
// boundary the robot keeps its speed and continues into the next segment; at a
// corner or the goal it stops exactly on the cell centre.
bool updateDrive(Robot& robot,
                 const Grid& grid,
                 float dt,
                 ReservationManager* reservations) {
    if (robot.path.empty() || robot.pathIdx + 1 >= robot.path.size()) {
        robot.speed = 0.0f;
        return true;
    }

    const Int2 current = robot.path[robot.pathIdx];
    const Int2 next = robot.path[robot.pathIdx + 1];
    robot.cell = current;
    robot.nextCell = next;

    if (reservations != nullptr) {
        reservations->tryLock(robot.id, current, false);
        if (!reservations->hasLock(robot.id, next)) {
            if (reservations->tryLock(robot.id, next, false)) {
                robot.waiting = false;
                robot.waitTimer = 0.0f;
                robot.replanCount = 0;
            } else {
                robot.waiting = true;
                robot.speed = 0.0f;
                robot.waitTimer += dt;
                if (robot.waitTimer >= cfg::kRobotMinWaitBeforeReplan) {
                    reservations->setStationary(robot.id, current, true);
                }
                tryRecoverFromWait(robot, grid, reservations);
                return false;
            }
        }
    }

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
        if (reservations != nullptr) {
            reservations->release(robot.id, current);
            const bool arrived = (robot.pathIdx + 1 >= robot.path.size());
            reservations->tryLock(robot.id, next, arrived);
        }

        if (goalSegment || turnAtEnd) {
            robot.speed = 0.0f;
        }
        if (robot.pathIdx + 1 >= robot.path.size()) {
            robot.speed = 0.0f;
            robot.waiting = false;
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
    robot.isRush = false;
    robot.isRestock = false;
    robot.taskRackCell = Int2{-1, -1};
    robot.taskRackLevel = -1;
    robot.taskAccessCell = Int2{-1, -1};
    robot.taskBayAccessCell = Int2{-1, -1};
    robot.taskBayDropCell = Int2{-1, -1};
    robot.state = RobotState::Idle;
    robot.speed = 0.0f;
    robot.stateTimer = 0.0f;
    robot.waitTimer = 0.0f;
    robot.replanCount = 0;
    robot.waiting = false;
}

}  // namespace

void initRobot(Robot& robot, int id, Int2 cell, const Grid& grid, float heading) {
    robot = Robot{};
    robot.id = id;
    robot.cell = cell;
    robot.nextCell = cell;
    robot.homeCell = cell;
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
                    Int2 bayDropCell,
                    ReservationManager* reservations) {
    if (robot.state != RobotState::Idle || robot.taskId >= 0 || robot.carrying) {
        return false;
    }
    if (!grid.isRack(rackCell.x, rackCell.z) || level < 0 ||
        level >= grid.levels() || !grid.isDrivable(accessCell.x, accessCell.z) ||
        !grid.isDrivable(bayAccessCell.x, bayAccessCell.z) ||
        !grid.isDrivable(bayDropCell.x, bayDropCell.z)) {
        return false;
    }

    std::vector<Int2> blocked;
    std::vector<Int2> soft;
    if (reservations != nullptr) {
        blocked = reservations->blockedCellsFor(robot.id);
        soft = reservations->softCellsFor(robot.id);
    }
    const PathResult toRack =
        findRobotPath(grid, robot.cell, accessCell, blocked, soft);
    if (toRack.empty()) {
        return false;
    }

    robot.taskId = taskId;
    robot.taskRackCell = rackCell;
    robot.taskRackLevel = level;
    robot.taskAccessCell = accessCell;
    robot.taskBayAccessCell = bayAccessCell;
    robot.taskBayDropCell = bayDropCell;
    robot.carrying = false;
    robot.isRestock = false;
    robot.targetLift = std::max(grid.shelfHeight(level), cfg::kRobotLiftMin);
    setPath(robot, grid, toRack, RobotState::ToRack, reservations);
    return true;
}

bool assignRestockTask(Robot& robot,
                       const Grid& grid,
                       int taskId,
                       Int2 rackCell,
                       int level,
                       Int2 accessCell,
                       Int2 bayAccessCell,
                       Int2 bayPickCell,
                       std::uint8_t variant,
                       ReservationManager* reservations) {
    if (robot.state != RobotState::Idle || robot.taskId >= 0 || robot.carrying) {
        return false;
    }
    if (!grid.isRack(rackCell.x, rackCell.z) || level < 0 ||
        level >= grid.levels() || !grid.isDrivable(accessCell.x, accessCell.z) ||
        !grid.isDrivable(bayAccessCell.x, bayAccessCell.z) ||
        !grid.isDrivable(bayPickCell.x, bayPickCell.z)) {
        return false;
    }

    std::vector<Int2> blocked;
    std::vector<Int2> soft;
    if (reservations != nullptr) {
        blocked = reservations->blockedCellsFor(robot.id);
        soft = reservations->softCellsFor(robot.id);
    }
    const PathResult toBay =
        findRobotPath(grid, robot.cell, bayAccessCell, blocked, soft);
    if (toBay.empty()) {
        return false;
    }

    robot.taskId = taskId;
    robot.taskRackCell = rackCell;
    robot.taskRackLevel = level;
    robot.taskAccessCell = accessCell;
    robot.taskBayAccessCell = bayAccessCell;
    robot.taskBayDropCell = bayPickCell;
    robot.carriedVariant = variant;
    robot.isRestock = true;
    robot.isRush = false;
    robot.carrying = false;
    robot.targetLift = std::max(grid.shelfHeight(level), cfg::kRobotLiftMin);
    setPath(robot, grid, toBay, RobotState::ToInboundBay, reservations);
    return true;
}

// Picks the best free bay station and reserves the complete route to it. If
// every station is currently claimed, the caller waits and tries again.
bool planBayRoute(Robot& robot,
                  const Grid& grid,
                  ReservationManager* reservations) {
    std::vector<Int2> blocked;
    std::vector<Int2> soft;
    if (reservations != nullptr) {
        blocked = reservations->blockedCellsFor(robot.id);
        soft = reservations->softCellsFor(robot.id);
    }

    auto tryStation = [&](int station) {
        const Int2 access{cfg::kRobotBayAccessCells[station][0],
                          cfg::kRobotBayAccessCells[station][1]};
        if (reservations != nullptr &&
            reservations->lockedByOther(access, robot.id)) {
            return false;
        }
        const PathResult route =
            findRobotPath(grid, robot.cell, access, blocked, soft);
        if (!route.found) {
            return false;
        }
        robot.taskBayAccessCell = access;
        robot.taskBayDropCell =
            Int2{cfg::kRobotBayDropCells[station][0],
                 cfg::kRobotBayDropCells[station][1]};
        if (reservations != nullptr) {
            reservations->tryLock(robot.id, access, true);
        }
        setPath(robot, grid, route, RobotState::ToBay, reservations);
        return true;
    };

    // Prefer the station assigned by the dispatcher. If that station is
    // unavailable, try the other free stations in shortest-route order.
    for (int station = 0; station < cfg::kBayStationCount; ++station) {
        const Int2 access{cfg::kRobotBayAccessCells[station][0],
                          cfg::kRobotBayAccessCells[station][1]};
        if (access == robot.taskBayAccessCell) {
            if (tryStation(station)) {
                return true;
            }
            break;
        }
    }

    std::vector<std::pair<int, int>> alternatives;
    for (int station = 0; station < cfg::kBayStationCount; ++station) {
        const Int2 access{cfg::kRobotBayAccessCells[station][0],
                          cfg::kRobotBayAccessCells[station][1]};
        if (access == robot.taskBayAccessCell ||
            (reservations != nullptr && reservations->lockedByOther(access, robot.id))) {
            continue;
        }
        const PathResult route =
            findRobotPath(grid, robot.cell, access, blocked, soft);
        if (route.found) {
            alternatives.emplace_back(route.cost, station);
        }
    }
    std::sort(alternatives.begin(), alternatives.end());
    for (const auto& [cost, station] : alternatives) {
        (void)cost;
        if (tryStation(station)) {
            return true;
        }
    }
    return false;
}

bool parkRobot(Robot& robot,
               const Grid& grid,
               Int2 homeCell,
               ReservationManager* reservations) {
    robot.homeCell = homeCell;
    if (robot.state != RobotState::Idle || robot.taskId >= 0 || robot.carrying ||
        homeCell.x < 0 || !grid.isDrivable(homeCell.x, homeCell.z)) {
        return false;
    }
    if (robot.cell == homeCell) {
        return true;
    }

    std::vector<Int2> blocked;
    std::vector<Int2> soft;
    if (reservations != nullptr) {
        blocked = reservations->blockedCellsFor(robot.id);
        soft = reservations->softCellsFor(robot.id);
    }
    const PathResult route =
        findRobotPath(grid, robot.cell, homeCell, blocked, soft);
    if (route.empty()) {
        return false;
    }
    setPath(robot, grid, route, RobotState::ToParking, reservations);
    return true;
}

Int2 findNearestFreeCharger(const Robot& robot,
                            const Grid& grid,
                            const std::vector<Robot>& robots,
                            const ReservationManager* reservations) {
    const auto& chargers = grid.chargerCells();
    if (chargers.empty()) {
        return Int2{-1, -1};
    }

    std::vector<Int2> blocked;
    std::vector<Int2> soft;
    if (reservations != nullptr) {
        blocked = reservations->blockedCellsFor(robot.id);
        soft = reservations->softCellsFor(robot.id);
    }

    Int2 bestCharger{-1, -1};
    int bestCost = std::numeric_limits<int>::max();

    for (const Int2& charger : chargers) {
        if (robot.cell == charger) {
            return charger;
        }

        bool occupied = false;
        for (const Robot& other : robots) {
            if (other.id == robot.id) continue;
            if (other.cell == charger || other.nextCell == charger) {
                occupied = true;
                break;
            }
            if ((other.state == RobotState::ToCharger || other.state == RobotState::Charging) &&
                !other.path.empty() && other.path.back() == charger) {
                occupied = true;
                break;
            }
            if (other.state == RobotState::Charging && other.cell == charger) {
                occupied = true;
                break;
            }
        }
        if (occupied) {
            continue;
        }

        const PathResult route = findRobotPath(grid, robot.cell, charger, blocked, soft);
        if (route.found && route.cost < bestCost) {
            bestCost = route.cost;
            bestCharger = charger;
        }
    }

    return bestCharger;
}

bool sendRobotToCharger(Robot& robot,
                        const Grid& grid,
                        Int2 chargerCell,
                        ReservationManager* reservations) {
    if (chargerCell.x < 0 || !grid.isDrivable(chargerCell.x, chargerCell.z)) {
        return false;
    }
    if (robot.cell == chargerCell) {
        robot.state = RobotState::Charging;
        robot.speed = 0.0f;
        robot.stateTimer = 0.0f;
        if (reservations != nullptr) {
            reservations->releaseAllExcept(robot.id, robot.cell);
            reservations->setStationary(robot.id, robot.cell, true);
        }
        return true;
    }

    std::vector<Int2> blocked;
    std::vector<Int2> soft;
    if (reservations != nullptr) {
        blocked = reservations->blockedCellsFor(robot.id);
        soft = reservations->softCellsFor(robot.id);
    }

    const PathResult route = findRobotPath(grid, robot.cell, chargerCell, blocked, soft);
    if (!route.found || route.empty()) {
        return false;
    }

    setPath(robot, grid, route, RobotState::ToCharger, reservations);
    robot.speed = 0.0f;
    return true;
}

RobotEvent updateRobot(Robot& robot,
                       const Grid& grid,
                       float dt,
                       ReservationManager* reservations,
                       float beaconSpeedMultiplier) {
    RobotEvent event;

    float effectiveMultiplier = beaconSpeedMultiplier;
    if (robot.isRush) {
        effectiveMultiplier *= 3.0f;
    }
    robot.beaconAngle = std::fmod(
        robot.beaconAngle + cfg::kRobotBeaconSpeed * effectiveMultiplier * dt, 2.0f * kPi);
    robot.battery = clampf(robot.battery, 0.0f, 1.0f);

    switch (robot.state) {
        case RobotState::Idle:
            robot.speed = 0.0f;
            break;

        case RobotState::ToRack:
            if (updateDrive(robot, grid, dt, reservations)) {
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
                if (!planBayRoute(robot, grid, reservations)) {
                    robot.state = RobotState::WaitForBay;
                    robot.speed = 0.0f;
                    robot.waitTimer = 0.0f;
                }
            }
            break;

        case RobotState::WaitForBay:
            robot.waitTimer += dt;
            if (robot.waitTimer >= 0.5f) {
                robot.waitTimer = 0.0f;
                if (!planBayRoute(robot, grid, reservations)) {
                    robot.speed = 0.0f;
                }
            }
            break;

        case RobotState::ToBay:
            if (updateDrive(robot, grid, dt, reservations)) {
                robot.state = RobotState::Drop;
                robot.speed = 0.0f;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::ToParking:
            if (updateDrive(robot, grid, dt, reservations)) {
                robot.state = RobotState::Idle;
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
                    if (reservations != nullptr) {
                        reservations->releaseAllExcept(robot.id, robot.cell);
                    }
                }
            }
            break;
        }

        case RobotState::ToCharger:
            if (updateDrive(robot, grid, dt, reservations)) {
                robot.state = RobotState::Charging;
                robot.speed = 0.0f;
                robot.stateTimer = 0.0f;
                if (reservations != nullptr) {
                    reservations->releaseAllExcept(robot.id, robot.cell);
                    reservations->setStationary(robot.id, robot.cell, true);
                }
            }
            break;

        case RobotState::Charging:
            robot.speed = 0.0f;
            robot.stateTimer += dt;
            robot.battery = std::min(1.0f, robot.battery + cfg::kRobotChargeRatePerSecond * dt);
            if (robot.battery >= cfg::kRobotChargedThreshold) {
                robot.battery = std::max(robot.battery, cfg::kRobotChargedThreshold);
                robot.state = RobotState::Idle;
                robot.stateTimer = 0.0f;
                robot.waitTimer = 0.0f;
                robot.replanCount = 0;
                if (reservations != nullptr) {
                    reservations->setStationary(robot.id, robot.cell, false);
                }
            }
            break;

        case RobotState::Broken:
        case RobotState::Waiting:
            robot.speed = 0.0f;
            break;

        case RobotState::ToInboundBay:
            if (updateDrive(robot, grid, dt, reservations)) {
                robot.state = RobotState::PickBay;
                robot.speed = 0.0f;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::PickBay: {
            const float target = headingTo(robot.taskBayAccessCell, robot.taskBayDropCell);
            robot.targetHeading = target;
            if (rotateToward(robot, target, dt)) {
                robot.stateTimer += dt;
                if (robot.stateTimer >= cfg::kRobotPickSeconds) {
                    robot.carrying = true;
                    event.type = RobotEventType::InboundPicked;
                    event.robotId = robot.id;
                    event.taskId = robot.taskId;
                    event.bayCell = robot.taskBayDropCell;
                    event.rackCell = robot.taskRackCell;
                    event.rackLevel = robot.taskRackLevel;
                    event.variant = robot.carriedVariant;

                    std::vector<Int2> blocked;
                    std::vector<Int2> soft;
                    if (reservations != nullptr) {
                        blocked = reservations->blockedCellsFor(robot.id);
                        soft = reservations->softCellsFor(robot.id);
                    }
                    const PathResult toRack =
                        findRobotPath(grid, robot.cell, robot.taskAccessCell, blocked, soft);
                    if (toRack.found && !toRack.empty()) {
                        setPath(robot, grid, toRack, RobotState::ToRackRestock, reservations);
                    } else {
                        robot.state = RobotState::WaitForRack;
                        robot.speed = 0.0f;
                        robot.waitTimer = 0.0f;
                    }
                }
            }
            break;
        }

        case RobotState::WaitForRack:
            robot.waitTimer += dt;
            if (robot.waitTimer >= 0.5f) {
                robot.waitTimer = 0.0f;
                std::vector<Int2> blocked;
                std::vector<Int2> soft;
                if (reservations != nullptr) {
                    blocked = reservations->blockedCellsFor(robot.id);
                    soft = reservations->softCellsFor(robot.id);
                }
                const PathResult toRack =
                    findRobotPath(grid, robot.cell, robot.taskAccessCell, blocked, soft);
                if (toRack.found && !toRack.empty()) {
                    setPath(robot, grid, toRack, RobotState::ToRackRestock, reservations);
                }
            }
            break;

        case RobotState::ToRackRestock:
            if (updateDrive(robot, grid, dt, reservations)) {
                robot.state = RobotState::AlignRestock;
                robot.speed = 0.0f;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::AlignRestock: {
            const float target = headingTo(robot.taskAccessCell, robot.taskRackCell);
            robot.targetHeading = target;
            if (rotateToward(robot, target, dt)) {
                robot.state = RobotState::LiftUpRestock;
                robot.stateTimer = 0.0f;
            }
            break;
        }

        case RobotState::LiftUpRestock:
            if (moveLiftToward(robot, robot.targetLift, dt)) {
                robot.state = RobotState::DropRack;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::DropRack:
            robot.stateTimer += dt;
            if (robot.stateTimer >= cfg::kRobotDropSeconds) {
                event.type = RobotEventType::Restocked;
                event.robotId = robot.id;
                event.taskId = robot.taskId;
                event.rackCell = robot.taskRackCell;
                event.rackLevel = robot.taskRackLevel;
                event.variant = robot.carriedVariant;
                event.bayCell = robot.taskBayDropCell;

                robot.carrying = false;
                robot.state = RobotState::LiftDownRestock;
                robot.stateTimer = 0.0f;
            }
            break;

        case RobotState::LiftDownRestock:
            if (moveLiftToward(robot, cfg::kRobotLiftMin, dt)) {
                robot.state = RobotState::Idle;
                robot.speed = 0.0f;
                robot.isRestock = false;
                robot.isRush = false;
                clearTask(robot);
                if (reservations != nullptr) {
                    reservations->releaseAllExcept(robot.id, robot.cell);
                }
            }
            break;
    }

    return event;
}
