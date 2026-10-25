// sim/pathfinding.cpp
#include "sim/pathfinding.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <queue>
#include <vector>

namespace {

constexpr int kInfinity = std::numeric_limits<int>::max() / 4;

struct Node {
    int f = 0;
    int g = 0;
    int index = 0;
};

// Min-heap on f. For equal f, prefer the node with the smaller g (closer to
// the goal), then the lower cell index. This makes paths deterministic without
// changing the optimal cost.
struct NodeCompare {
    bool operator()(const Node& a, const Node& b) const {
        if (a.f != b.f) {
            return a.f > b.f;
        }
        if (a.g != b.g) {
            return a.g < b.g;
        }
        return a.index > b.index;
    }
};

int manhattan(Int2 a, Int2 b) {
    return std::abs(a.x - b.x) + std::abs(a.z - b.z);
}

int cellIndex(const Grid& grid, Int2 cell) {
    return cell.z * grid.width() + cell.x;
}

// Vertical aisles alternate direction in double-lane pairs:
// Southbound (increasing z): x = 0, 4, 8, 12
// Northbound (decreasing z): x = 1, 5, 9, 13
// Cross-aisles (z <= 1, z in {6, 7}, z >= 11) and the open area (x >= 16)
// are bidirectional. This eliminates head-on deadlocks in vertical aisles.
bool oneWayAllows(const Int2& from, const Int2& to) {
    if (from.x != to.x || from.x >= 16) {
        return true;
    }
    if ((from.z <= 1 && to.z <= 1) ||
        ((from.z == 6 || from.z == 7) && (to.z == 6 || to.z == 7)) ||
        (from.z >= 11 && to.z >= 11)) {
        return true;
    }
    if (from.x == 0 || from.x == 4 || from.x == 8 || from.x == 12) {
        return to.z >= from.z;
    }
    if (from.x == 1 || from.x == 5 || from.x == 9 || from.x == 13) {
        return to.z <= from.z;
    }
    return true;
}

}  // namespace

PathResult findPath(const Grid& grid,
                    Int2 start,
                    Int2 goal,
                    const std::vector<Int2>& blockedCells,
                    bool oneWayAisles) {
    PathResult result;

    if (!grid.inBounds(start.x, start.z) || !grid.inBounds(goal.x, goal.z)) {
        return result;
    }
    if (!grid.isDrivable(start.x, start.z) || !grid.isDrivable(goal.x, goal.z)) {
        return result;
    }

    const int cellCount = grid.width() * grid.height();
    std::vector<std::uint8_t> blocked(static_cast<std::size_t>(cellCount), 0);
    for (const Int2& cell : blockedCells) {
        if (grid.inBounds(cell.x, cell.z)) {
            blocked[static_cast<std::size_t>(cellIndex(grid, cell))] = 1;
        }
    }

    const int startIndex = cellIndex(grid, start);
    const int goalIndex = cellIndex(grid, goal);
    if (blocked[static_cast<std::size_t>(startIndex)] != 0 ||
        blocked[static_cast<std::size_t>(goalIndex)] != 0) {
        return result;
    }

    if (start == goal) {
        result.cells.push_back(start);
        result.cost = 0;
        result.found = true;
        return result;
    }

    std::vector<int> gScore(static_cast<std::size_t>(cellCount), kInfinity);
    std::vector<int> parent(static_cast<std::size_t>(cellCount), -1);
    std::vector<std::uint8_t> closed(static_cast<std::size_t>(cellCount), 0);

    // Manhattan distance is consistent on a 4-connected unit-cost grid, so a
    // node popped from the open set is final and closed nodes never reopen.
    std::priority_queue<Node, std::vector<Node>, NodeCompare> open;
    gScore[static_cast<std::size_t>(startIndex)] = 0;
    open.push(Node{manhattan(start, goal), 0, startIndex});

    // Four-connected neighbours: north, east, south, west. Every move costs 1.
    static const Int2 kNeighbours[4] = {
        {0, -1}, {1, 0}, {0, 1}, {-1, 0},
    };

    bool reachedGoal = false;
    while (!open.empty()) {
        const Node current = open.top();
        open.pop();

        const std::size_t currentIndex = static_cast<std::size_t>(current.index);
        if (closed[currentIndex] != 0 || current.g != gScore[currentIndex]) {
            continue;
        }

        if (current.index == goalIndex) {
            reachedGoal = true;
            break;
        }

        closed[currentIndex] = 1;
        const Int2 currentCell{current.index % grid.width(),
                               current.index / grid.width()};

        for (const Int2& offset : kNeighbours) {
            const Int2 next{currentCell.x + offset.x, currentCell.z + offset.z};
            if (!grid.inBounds(next.x, next.z) || !grid.isDrivable(next.x, next.z)) {
                continue;
            }
            if (oneWayAisles && !oneWayAllows(currentCell, next)) {
                continue;
            }

            const int nextIndex = cellIndex(grid, next);
            if (blocked[static_cast<std::size_t>(nextIndex)] != 0 ||
                closed[static_cast<std::size_t>(nextIndex)] != 0) {
                continue;
            }

            const int tentativeG = current.g + 1;
            if (tentativeG < gScore[static_cast<std::size_t>(nextIndex)]) {
                gScore[static_cast<std::size_t>(nextIndex)] = tentativeG;
                parent[static_cast<std::size_t>(nextIndex)] = current.index;
                open.push(Node{tentativeG + manhattan(next, goal),
                               tentativeG,
                               nextIndex});
            }
        }
    }

    if (!reachedGoal) {
        return result;
    }

    // Walk parents back from the goal. The guard is defensive: a malformed
    // parent chain should return an empty path rather than loop forever.
    for (int index = goalIndex; index != -1; index = parent[static_cast<std::size_t>(index)]) {
        result.cells.push_back(Int2{index % grid.width(), index / grid.width()});
        if (result.cells.size() > static_cast<std::size_t>(cellCount)) {
            result.cells.clear();
            return result;
        }
    }
    std::reverse(result.cells.begin(), result.cells.end());

    if (result.cells.empty() || result.cells.front() != start ||
        result.cells.back() != goal) {
        result.cells.clear();
        return result;
    }

    result.cost = static_cast<int>(result.cells.size()) - 1;
    result.found = true;

    // Record every interior corner. A straight path has no turn points; an L
    // shape has exactly one, at the corner cell shared by its two legs.
    for (std::size_t i = 1; i + 1 < result.cells.size(); ++i) {
        const Int2 previous = result.cells[i - 1];
        const Int2 current = result.cells[i];
        const Int2 next = result.cells[i + 1];
        const int dx0 = current.x - previous.x;
        const int dz0 = current.z - previous.z;
        const int dx1 = next.x - current.x;
        const int dz1 = next.z - current.z;
        if (dx0 != dx1 || dz0 != dz1) {
            result.turnPoints.push_back(current);
        }
    }

    return result;
}
