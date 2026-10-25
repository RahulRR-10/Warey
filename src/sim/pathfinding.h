// sim/pathfinding.h
// Four-connected A* over the warehouse grid.
//
// Paths are lists of cell coordinates including both endpoints. Turn points
// are the interior cells where the path changes direction; Phase 6 can use them
// to decelerate, rotate in place, and accelerate again without inspecting every
// straight cell.
#pragma once

#include <vector>

#include "sim/grid.h"

struct PathResult {
    std::vector<Int2> cells;
    std::vector<Int2> turnPoints;
    int cost = 0;  // number of cell-to-cell steps; cells.size() - 1
    bool found = false;

    bool empty() const { return !found || cells.empty(); }
};

// Finds the shortest 4-connected path from start to goal. Only drivable cells
// are considered. blockedCells adds temporary obstacles such as other robots or
// broken robots; blocked start or goal cells make the path unreachable. Rack
// cells, out-of-bounds endpoints and disconnected goals return an empty result.
//
// The search uses a Manhattan heuristic. Ties are resolved deterministically so
// repeated calls on the same map produce the same path.
PathResult findPath(const Grid& grid,
                    Int2 start,
                    Int2 goal,
                    const std::vector<Int2>& blockedCells = {},
                    bool oneWayAisles = false,
                    int turnPenalty = 0,
                    const std::vector<Int2>& penaltyCells = {},
                    int cellPenalty = 6);
