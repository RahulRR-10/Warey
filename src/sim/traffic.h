// sim/traffic.h
// Cooperative multi-robot traffic manager. Sits above the reservation layer and
// coordinates path planning across the entire fleet to prevent deadlocks before
// they happen rather than reacting to them after the fact.
//
// Key strategies:
//   1. Dynamic Priority Ordering: robots carrying parcels have highest priority,
//      followed by those heading to bays, active pickers, and idle/parking robots.
//      Higher-priority robots claim cell locks and move first each tick.
//   2. Wait-For Graph Cycle Detection: when robot A waits on cell held by robot B,
//      and B waits on A (or an n-way cycle), the lowest-priority robot in the cycle
//      forward-detours around the contested cells to break the cycle.
//   3. Stuck Detection & Emergency Recovery: tracks time spent waiting per robot;
//      if a robot is genuinely stuck for extended periods, an emergency forward
//      reroute is computed avoiding all other robots.
//   4. Directed Guidepath Flow: works synergistically with the one-way arterial
//      corridors to eliminate head-on collisions at the topological level.
#pragma once

#include <cstdint>
#include <vector>

#include "sim/grid.h"
#include "sim/reservation.h"
#include "sim/robot.h"

// Compact record of which cell each robot is waiting on, used to build the
// wait-for graph every tick.
struct WaitEdge {
    int waitingRobotId = -1;
    int blockingRobotId = -1;
    Int2 contestedCell{-1, -1};
};

class TrafficManager {
public:
    void reset(const Grid& grid, int robotCount);

    // Called once per tick before individual robot updates. Analyses the fleet
    // state, detects deadlocks, assigns dynamic priorities and issues yield /
    // reroute commands via the robots' path and wait state.
    void update(const Grid& grid,
                std::vector<Robot>& robots,
                ReservationManager& reservations,
                float dt);

    // Dynamic priority for traffic ordering. Higher values move first.
    int priority(const Robot& robot) const;

    // Returns true if the given robot should yield this tick (pull over, wait,
    // or reroute) to let a higher-priority robot through.
    bool shouldYield(int robotId) const;

    // Number of deadlock cycles detected since reset.
    int deadlocksResolved() const { return deadlocksResolved_; }

    // Number of proactive reroutes issued.
    int proactiveReroutes() const { return proactiveReroutes_; }

    // Traffic heatmap visit tracking (Phase 13 / 15)
    const std::vector<float>& heatmap() const { return heatmap_; }
    float cellHeat(int x, int z, int gridWidth) const {
        const std::size_t idx = static_cast<std::size_t>(z * gridWidth + x);
        return idx < heatmap_.size() ? heatmap_[idx] : 0.0f;
    }

private:
    // Build a wait-for graph from current robot positions and reservations.
    std::vector<WaitEdge> buildWaitGraph(
        const std::vector<Robot>& robots,
        const ReservationManager& reservations) const;

    // Find all cycles in the wait-for graph. Each cycle is a list of robot IDs.
    std::vector<std::vector<int>> findCycles(
        const std::vector<WaitEdge>& edges,
        int robotCount) const;

    // Resolve a deadlock cycle by rerouting the lowest-priority robot.
    void resolveCycle(const std::vector<int>& cycle,
                      const Grid& grid,
                      std::vector<Robot>& robots,
                      ReservationManager& reservations);

    // Check if a robot has been stuck (same cell, waiting) for too long and
    // force emergency recovery.
    void checkStuckRobots(const Grid& grid,
                          std::vector<Robot>& robots,
                          ReservationManager& reservations,
                          float dt);

    int robotCount_ = 0;
    int deadlocksResolved_ = 0;
    int proactiveReroutes_ = 0;
    std::vector<float> heatmap_;

    // Per-robot tracking for stuck detection.
    struct RobotTracker {
        Int2 lastCell{-1, -1};
        float stuckTimer = 0.0f;
        int consecutiveWaits = 0;
        bool yieldThisTick = false;
    };
    std::vector<RobotTracker> trackers_;
};
