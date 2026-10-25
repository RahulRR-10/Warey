// sim/traffic.cpp
// Cooperative multi-robot traffic management. Sits above the reservation layer
// and coordinates path planning across the entire fleet to prevent deadlocks.
#include "sim/traffic.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <unordered_set>

#include "config.h"
#include "sim/pathfinding.h"

namespace {

// Dynamic priority: higher value = more important = moves first.
// Loaded robots carrying boxes are highest priority so they unload and clear the bays.
int computePriority(const Robot& robot) {
    if (robot.state == RobotState::Broken) {
        return -1;
    }
    if (robot.isRush) {
        return 10;  // VIP priority: rush order preempts all normal traffic
    }
    if (robot.carrying) {
        return 4;  // highest standard: carrying parcel, deliver ASAP
    }
    switch (robot.state) {
        case RobotState::ToBay:
        case RobotState::Drop:
        case RobotState::WaitForBay:
        case RobotState::ToRackRestock:
        case RobotState::AlignRestock:
        case RobotState::LiftUpRestock:
        case RobotState::DropRack:
            return 3;  // heading to or at delivery/storage
        case RobotState::ToRack:
        case RobotState::Align:
        case RobotState::LiftUp:
        case RobotState::Pick:
        case RobotState::LiftDown:
        case RobotState::ToInboundBay:
        case RobotState::PickBay:
        case RobotState::WaitForRack:
        case RobotState::LiftDownRestock:
            return 2;  // active retrieval/restock task
        case RobotState::ToParking:
            return 0;  // returning to park
        case RobotState::Idle:
        case RobotState::Waiting:
            return 0;
        default:
            return 1;
    }
}

}  // namespace

void TrafficManager::reset(const Grid& grid, int robotCount) {
    robotCount_ = robotCount;
    deadlocksResolved_ = 0;
    proactiveReroutes_ = 0;
    trackers_.assign(static_cast<std::size_t>(robotCount), RobotTracker{});
    heatmap_.assign(static_cast<std::size_t>(grid.width() * grid.height()), 0.0f);
}

void TrafficManager::update(const Grid& grid,
                            std::vector<Robot>& robots,
                            ReservationManager& reservations,
                            float dt) {
    if (dt > 0.0f) {
        if (heatmap_.size() != static_cast<std::size_t>(grid.width() * grid.height())) {
            heatmap_.assign(static_cast<std::size_t>(grid.width() * grid.height()), 0.0f);
        }
        const float decay = std::max(0.0f, 1.0f - 0.035f * dt);
        for (float& h : heatmap_) {
            h *= decay;
        }
        for (const Robot& robot : robots) {
            if (robot.cell.x >= 0 && robot.cell.x < grid.width() &&
                robot.cell.z >= 0 && robot.cell.z < grid.height()) {
                const std::size_t idx = static_cast<std::size_t>(robot.cell.z * grid.width() + robot.cell.x);
                if (idx < heatmap_.size()) {
                    heatmap_[idx] += dt * 1.5f;
                }
            }
        }
    }

    for (auto& tracker : trackers_) {
        tracker.yieldThisTick = false;
    }

    // 1. Detect and resolve deadlock cycles in the wait-for graph.
    const auto edges = buildWaitGraph(robots, reservations);
    if (!edges.empty()) {
        const auto cycles = findCycles(edges, robotCount_);
        for (const auto& cycle : cycles) {
            resolveCycle(cycle, grid, robots, reservations);
        }
    }

    // 2. Detect and recover genuinely stuck robots (stuck > timeout).
    checkStuckRobots(grid, robots, reservations, dt);
}

int TrafficManager::priority(const Robot& robot) const {
    return computePriority(robot);
}

bool TrafficManager::shouldYield(int robotId) const {
    if (robotId <= 0 || robotId > robotCount_) {
        return false;
    }
    return trackers_[static_cast<std::size_t>(robotId - 1)].yieldThisTick;
}

std::vector<WaitEdge> TrafficManager::buildWaitGraph(
    const std::vector<Robot>& robots,
    const ReservationManager& reservations) const {
    std::vector<WaitEdge> edges;

    for (const Robot& robot : robots) {
        if (!robot.waiting || robot.state == RobotState::Idle ||
            robot.state == RobotState::Broken) {
            continue;
        }

        const Int2 contested = robot.nextCell;
        if (contested.x < 0) {
            continue;
        }

        const int blocker = reservations.owner(contested);
        if (blocker < 0 || blocker == robot.id) {
            continue;
        }

        WaitEdge edge;
        edge.waitingRobotId = robot.id;
        edge.blockingRobotId = blocker;
        edge.contestedCell = contested;
        edges.push_back(edge);
    }

    return edges;
}

std::vector<std::vector<int>> TrafficManager::findCycles(
    const std::vector<WaitEdge>& edges,
    int robotCount) const {
    (void)robotCount;
    std::unordered_map<int, int> waitFor;
    for (const auto& edge : edges) {
        waitFor[edge.waitingRobotId] = edge.blockingRobotId;
    }

    std::vector<std::vector<int>> cycles;
    std::unordered_set<int> visited;

    for (const auto& [startId, _] : waitFor) {
        if (visited.count(startId) > 0) {
            continue;
        }

        std::vector<int> chain;
        std::unordered_set<int> inChain;
        int current = startId;

        while (current >= 0 && visited.count(current) == 0 &&
               inChain.count(current) == 0) {
            chain.push_back(current);
            inChain.insert(current);
            auto it = waitFor.find(current);
            current = (it != waitFor.end()) ? it->second : -1;
        }

        for (int id : chain) {
            visited.insert(id);
        }

        if (current >= 0 && inChain.count(current) > 0) {
            std::vector<int> cycle;
            bool recording = false;
            for (int id : chain) {
                if (id == current) {
                    recording = true;
                }
                if (recording) {
                    cycle.push_back(id);
                }
            }
            if (cycle.size() >= 2) {
                cycles.push_back(std::move(cycle));
            }
        }
    }

    return cycles;
}

void TrafficManager::resolveCycle(const std::vector<int>& cycle,
                                  const Grid& grid,
                                  std::vector<Robot>& robots,
                                  ReservationManager& reservations) {
    if (cycle.empty()) {
        return;
    }

    // Find the lowest-priority robot in the cycle to yield/reroute.
    int lowestPriority = 999;
    int yieldRobotId = -1;
    for (int id : cycle) {
        for (const Robot& robot : robots) {
            if (robot.id == id) {
                const int p = computePriority(robot);
                if (p < lowestPriority ||
                    (p == lowestPriority && id > yieldRobotId)) {
                    lowestPriority = p;
                    yieldRobotId = id;
                }
                break;
            }
        }
    }

    if (yieldRobotId < 0) {
        return;
    }

    Robot* yielder = nullptr;
    for (Robot& robot : robots) {
        if (robot.id == yieldRobotId) {
            yielder = &robot;
            break;
        }
    }
    if (yielder == nullptr) {
        return;
    }

    const Int2 goal = yielder->path.empty()
                          ? yielder->homeCell
                          : yielder->path.back();
    if (goal.x < 0) {
        return;
    }

    std::vector<Int2> blocked = reservations.blockedCellsFor(yielder->id);
    for (int id : cycle) {
        if (id == yieldRobotId) continue;
        for (const Robot& r : robots) {
            if (r.id == id) {
                blocked.push_back(r.cell);
                if (r.nextCell.x >= 0) blocked.push_back(r.nextCell);
                break;
            }
        }
    }
    const std::vector<Int2> soft = reservations.softCellsFor(yielder->id);

    // Forward detour: try to find an alternative forward route avoiding the cycle.
    const PathResult altPath = findRobotPath(grid, yielder->cell, goal, blocked, soft);
    if (altPath.found && !altPath.empty()) {
        yielder->path = altPath.cells;
        yielder->pathTurnPoints = altPath.turnPoints;
        yielder->pathIdx = 0;
        yielder->waitTimer = 0.0f;
        yielder->replanCount = 0;
        yielder->waiting = false;
        ++deadlocksResolved_;
        std::printf("[traffic-mgr] cycle of %zu resolved: robot #%d forward-rerouted\n",
                    cycle.size(), yieldRobotId);
        std::fflush(stdout);
    } else {
        // If no alternate route exists, reset the timer to let the cycle progress naturally.
        yielder->waitTimer = 0.0f;
    }
}

void TrafficManager::checkStuckRobots(const Grid& grid,
                                     std::vector<Robot>& robots,
                                     ReservationManager& reservations,
                                     float dt) {
    for (Robot& robot : robots) {
        if (robot.id <= 0 || robot.id > robotCount_) {
            continue;
        }
        auto& tracker = trackers_[static_cast<std::size_t>(robot.id - 1)];

        if (robot.state == RobotState::Idle ||
            robot.state == RobotState::Broken ||
            robot.state == RobotState::Charging) {
            tracker.stuckTimer = 0.0f;
            tracker.lastCell = robot.cell;
            continue;
        }

        if (robot.cell == tracker.lastCell && robot.waiting) {
            tracker.stuckTimer += dt;
        } else {
            tracker.stuckTimer = 0.0f;
            tracker.lastCell = robot.cell;
        }

        // Only after an extended timeout (kDeadlockTeleportTimeout, e.g. 10s)
        // do we attempt emergency rerouting.
        if (tracker.stuckTimer >= cfg::kDeadlockTeleportTimeout) {
            tracker.stuckTimer = 0.0f;
            const Int2 goal = robot.path.empty() ? robot.homeCell : robot.path.back();
            if (goal.x < 0) continue;

            std::vector<Int2> blocked = reservations.blockedCellsFor(robot.id);
            if (robot.nextCell.x >= 0) blocked.push_back(robot.nextCell);

            const PathResult rescue = findRobotPath(grid, robot.cell, goal, blocked);
            if (rescue.found && !rescue.empty()) {
                reservations.releaseAllExcept(robot.id, robot.cell);
                robot.path = rescue.cells;
                robot.pathTurnPoints = rescue.turnPoints;
                robot.pathIdx = 0;
                robot.waitTimer = 0.0f;
                robot.replanCount = 0;
                robot.waiting = false;
                std::printf("[traffic-mgr] emergency forward-reroute for robot #%d at (%d,%d)\n",
                            robot.id, robot.cell.x, robot.cell.z);
                std::fflush(stdout);
            }
        }
    }
}