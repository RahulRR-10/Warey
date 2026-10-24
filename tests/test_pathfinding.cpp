// tests/test_pathfinding.cpp
// Phase 5 A* checks: shortest distance, rack avoidance, blocked cells, turn
// points, unreachable goals and start == goal. No GL context is needed.
#include <cstdio>
#include <cstdlib>
#include <queue>
#include <string>
#include <vector>

#include "sim/grid.h"
#include "sim/pathfinding.h"

namespace {

int failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message.c_str());
        ++failures;
    }
}

bool isBlocked(const std::vector<Int2>& blockedCells, Int2 cell) {
    for (const Int2& blocked : blockedCells) {
        if (blocked == cell) {
            return true;
        }
    }
    return false;
}

bool containsCell(const std::vector<Int2>& cells, Int2 target) {
    for (const Int2& cell : cells) {
        if (cell == target) {
            return true;
        }
    }
    return false;
}

int manhattan(Int2 a, Int2 b) {
    return std::abs(a.x - b.x) + std::abs(a.z - b.z);
}

// Independent breadth-first reference used to verify that A* returned the
// shortest possible 4-connected distance.
int bfsDistance(const Grid& grid,
                Int2 start,
                Int2 goal,
                const std::vector<Int2>& blockedCells) {
    if (!grid.inBounds(start.x, start.z) || !grid.inBounds(goal.x, goal.z) ||
        !grid.isDrivable(start.x, start.z) || !grid.isDrivable(goal.x, goal.z) ||
        isBlocked(blockedCells, start) || isBlocked(blockedCells, goal)) {
        return -1;
    }

    const int width = grid.width();
    const int height = grid.height();
    std::vector<int> distance(static_cast<std::size_t>(width) *
                                  static_cast<std::size_t>(height),
                              -1);
    std::queue<Int2> frontier;
    const int startIndex = start.z * width + start.x;
    distance[static_cast<std::size_t>(startIndex)] = 0;
    frontier.push(start);

    static const Int2 kNeighbours[4] = {
        {0, -1}, {1, 0}, {0, 1}, {-1, 0},
    };

    while (!frontier.empty()) {
        const Int2 current = frontier.front();
        frontier.pop();
        if (current == goal) {
            return distance[static_cast<std::size_t>(current.z * width + current.x)];
        }

        const int currentDistance =
            distance[static_cast<std::size_t>(current.z * width + current.x)];
        for (const Int2& offset : kNeighbours) {
            const Int2 next{current.x + offset.x, current.z + offset.z};
            if (!grid.inBounds(next.x, next.z) || !grid.isDrivable(next.x, next.z) ||
                isBlocked(blockedCells, next)) {
                continue;
            }
            const std::size_t nextIndex =
                static_cast<std::size_t>(next.z * width + next.x);
            if (distance[nextIndex] >= 0) {
                continue;
            }
            distance[nextIndex] = currentDistance + 1;
            frontier.push(next);
        }
    }

    return -1;
}

std::vector<Int2> expectedTurnPoints(const std::vector<Int2>& cells) {
    std::vector<Int2> turns;
    for (std::size_t i = 1; i + 1 < cells.size(); ++i) {
        const Int2 previous = cells[i - 1];
        const Int2 current = cells[i];
        const Int2 next = cells[i + 1];
        const int dx0 = current.x - previous.x;
        const int dz0 = current.z - previous.z;
        const int dx1 = next.x - current.x;
        const int dz1 = next.z - current.z;
        if (dx0 != dx1 || dz0 != dz1) {
            turns.push_back(current);
        }
    }
    return turns;
}

void checkPath(const Grid& grid,
               Int2 start,
               Int2 goal,
               const std::vector<Int2>& blockedCells,
               const PathResult& path,
               const char* label) {
    const std::string prefix(label);
    expect(path.found, prefix + " reports a path");
    if (!path.found) {
        return;
    }

    expect(!path.cells.empty(), prefix + " has cells");
    if (path.cells.empty()) {
        return;
    }

    expect(path.cells.front() == start, prefix + " starts at the requested cell");
    expect(path.cells.back() == goal, prefix + " ends at the requested cell");
    expect(path.cost == static_cast<int>(path.cells.size()) - 1,
           prefix + " cost equals the number of steps");

    for (std::size_t i = 0; i < path.cells.size(); ++i) {
        const Int2 cell = path.cells[i];
        expect(grid.inBounds(cell.x, cell.z), prefix + " stays in bounds");
        expect(grid.isDrivable(cell.x, cell.z), prefix + " never crosses a rack");
        expect(!isBlocked(blockedCells, cell), prefix + " avoids blocked cells");
        if (i > 0) {
            expect(manhattan(path.cells[i - 1], cell) == 1,
                   prefix + " moves exactly one 4-connected cell per step");
        }
    }

    const int reference = bfsDistance(grid, start, goal, blockedCells);
    expect(reference >= 0 && path.cost == reference,
           prefix + " is shortest (A* cost matches BFS)");

    expect(path.turnPoints == expectedTurnPoints(path.cells),
           prefix + " turn points match the path corners");
}

}  // namespace

int main() {
    Grid grid;
    grid.generate();

    const std::vector<Int2> noBlockedCells;

    const PathResult straight =
        findPath(grid, Int2{0, 11}, Int2{3, 11}, noBlockedCells);
    checkPath(grid, Int2{0, 11}, Int2{3, 11}, noBlockedCells, straight, "straight");
    expect(straight.found && straight.cells.size() == 4 && straight.cost == 3 &&
               straight.turnPoints.empty(),
           "straight run has four cells, three steps and no turns");

    const PathResult corner =
        findPath(grid, Int2{0, 11}, Int2{4, 9}, noBlockedCells);
    checkPath(grid, Int2{0, 11}, Int2{4, 9}, noBlockedCells, corner, "corner");
    expect(corner.found && corner.cells.size() == 7 && corner.cost == 6,
           "corner run has seven cells and six steps");
    expect(corner.turnPoints.size() == 1 && corner.turnPoints[0] == Int2{4, 11},
           "corner turn point is the shared cell (4,11)");

    // A long route around the rack block exercises many straight cells and two
    // turns, while the BFS reference confirms optimality.
    const PathResult longRoute =
        findPath(grid, Int2{4, 2}, Int2{20, 6}, noBlockedCells);
    checkPath(grid, Int2{4, 2}, Int2{20, 6}, noBlockedCells, longRoute, "long route");
    expect(longRoute.found && longRoute.turnPoints.size() >= 1 &&
               longRoute.turnPoints.size() <= 2,
           "long route uses the central cross-aisle with at most two turns");

    const PathResult rightSide =
        findPath(grid, Int2{15, 11}, Int2{23, 0}, noBlockedCells);
    checkPath(grid, Int2{15, 11}, Int2{23, 0}, noBlockedCells, rightSide,
              "right-side route");

    const PathResult topAisle =
        findPath(grid, Int2{0, 0}, Int2{20, 0}, noBlockedCells);
    checkPath(grid, Int2{0, 0}, Int2{20, 0}, noBlockedCells, topAisle, "top aisle");

    // Blocking the natural corner forces a detour through the top cross-aisle.
    const std::vector<Int2> blockedCorner = {Int2{4, 11}};
    const PathResult detour =
        findPath(grid, Int2{0, 11}, Int2{4, 9}, blockedCorner);
    checkPath(grid, Int2{0, 11}, Int2{4, 9}, blockedCorner, detour, "detour");
    expect(detour.found && detour.cost > corner.cost,
           "blocking the corner produces a longer route");
    expect(!containsCell(detour.cells, Int2{4, 11}),
           "detour does not contain the blocked corner");

    // Rack cells are not legal endpoints.
    const PathResult rackGoal =
        findPath(grid, Int2{0, 11}, Int2{2, 2}, noBlockedCells);
    expect(rackGoal.empty(), "rack goal returns an empty path");
    expect(findPath(grid, Int2{2, 2}, Int2{0, 11}, noBlockedCells).empty(),
           "rack start returns an empty path");

    // Blocked goal, blocked start and out-of-bounds endpoints all fail safely.
    const PathResult blockedGoal =
        findPath(grid, Int2{0, 11}, Int2{3, 11}, {Int2{3, 11}});
    expect(blockedGoal.empty(), "blocked goal returns an empty path");

    const PathResult blockedStart =
        findPath(grid, Int2{0, 11}, Int2{3, 11}, {Int2{0, 11}});
    expect(blockedStart.empty(), "blocked start returns an empty path");

    expect(findPath(grid, Int2{-1, 0}, Int2{3, 11}).empty(),
           "out-of-bounds start returns an empty path");
    expect(findPath(grid, Int2{0, 11}, Int2{24, 0}).empty(),
           "out-of-bounds goal returns an empty path");

    // Zero-length route.
    const PathResult sameCell =
        findPath(grid, Int2{0, 11}, Int2{0, 11}, noBlockedCells);
    checkPath(grid, Int2{0, 11}, Int2{0, 11}, noBlockedCells, sameCell,
              "start equals goal");
    expect(sameCell.found && sameCell.cells.size() == 1 && sameCell.cost == 0 &&
               sameCell.turnPoints.empty(),
           "start == goal is one cell with zero steps");

    if (failures == 0) {
        std::printf("pathfinding_test: PASS\n");
        return 0;
    }
    std::fprintf(stderr, "pathfinding_test: %d failure(s)\n", failures);
    return 1;
}
