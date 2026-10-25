// sim/reservation.h
// Phase 8 cell reservations and robot-aware path planning.
//
// The reservation manager is a small ownership map: a robot owns its current
// cell and may reserve the next cell before entering it. Two robots can never
// own or reserve the same cell, which is the foundation for zero overlaps.
#pragma once

#include <vector>

#include "sim/grid.h"
#include "sim/pathfinding.h"

class ReservationManager {
public:
    void reset(const Grid& grid);

    // Seeds a robot's current cell. Any previous locks for that robot are
    // released first, so this is also safe to use after a teleport/reset.
    void seed(int robotId, Int2 cell);

    bool tryLock(int robotId, Int2 cell, bool stationary = true);
    bool hasLock(int robotId, Int2 cell) const;
    void release(int robotId, Int2 cell);
    void releaseAll(int robotId);
    void releaseAllExcept(int robotId, Int2 keep);
    void setStationary(int robotId, Int2 cell, bool stationary);
    bool isStationary(Int2 cell) const;

    // Atomically reserves every cell in a planned route. If any cell is owned
    // by another robot, nothing is changed and false is returned.
    bool reservePath(int robotId, const std::vector<Int2>& cells);

    int owner(Int2 cell) const;
    bool lockedByOther(Int2 cell, int robotId) const;
    std::vector<Int2> blockedCellsFor(int robotId) const;
    std::vector<Int2> softCellsFor(int robotId) const;

private:
    int index(Int2 cell) const;
    bool inBounds(Int2 cell) const;

    int width_ = 0;
    int height_ = 0;
    std::vector<int> owner_;
    std::vector<std::uint8_t> stationary_;
};

// Plans a robot route while treating charger and bay cells as non-traversable
// unless one of them is the actual start or goal. extraBlockedCells is used for
// stationary robots, broken robots and temporary obstacles. softPenaltyCells is
// used for moving traffic so A* can detour around congestion when viable.
PathResult findRobotPath(const Grid& grid,
                         Int2 start,
                         Int2 goal,
                         const std::vector<Int2>& extraBlockedCells = {},
                         const std::vector<Int2>& softPenaltyCells = {});
