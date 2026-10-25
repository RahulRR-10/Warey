// sim/reservation.cpp
// Phase 8 reservation ownership and robot-aware A* wrapper.
#include "sim/reservation.h"

#include <algorithm>
#include <cstddef>

#include "config.h"

void ReservationManager::reset(const Grid& grid) {
    width_ = grid.width();
    height_ = grid.height();
    owner_.assign(static_cast<std::size_t>(width_ * height_), -1);
    stationary_.assign(static_cast<std::size_t>(width_ * height_), 0);
}

int ReservationManager::index(Int2 cell) const {
    return cell.z * width_ + cell.x;
}

bool ReservationManager::inBounds(Int2 cell) const {
    return cell.x >= 0 && cell.x < width_ && cell.z >= 0 && cell.z < height_;
}

void ReservationManager::seed(int robotId, Int2 cell) {
    releaseAll(robotId);
    tryLock(robotId, cell, true);
}

bool ReservationManager::tryLock(int robotId, Int2 cell, bool stationary) {
    if (!inBounds(cell) || robotId < 0) {
        return false;
    }
    const std::size_t idx = static_cast<std::size_t>(index(cell));
    int& currentOwner = owner_[idx];
    if (currentOwner == -1 || currentOwner == robotId) {
        currentOwner = robotId;
        if (stationary) {
            stationary_[idx] = 1;
        }
        return true;
    }
    return false;
}

bool ReservationManager::hasLock(int robotId, Int2 cell) const {
    return inBounds(cell) &&
           owner_[static_cast<std::size_t>(index(cell))] == robotId;
}

void ReservationManager::release(int robotId, Int2 cell) {
    if (!inBounds(cell)) {
        return;
    }
    const std::size_t idx = static_cast<std::size_t>(index(cell));
    int& currentOwner = owner_[idx];
    if (currentOwner == robotId) {
        currentOwner = -1;
        stationary_[idx] = 0;
    }
}

void ReservationManager::releaseAll(int robotId) {
    for (std::size_t i = 0; i < owner_.size(); ++i) {
        if (owner_[i] == robotId) {
            owner_[i] = -1;
            stationary_[i] = 0;
        }
    }
}

void ReservationManager::releaseAllExcept(int robotId, Int2 keep) {
    const int keepIndex = inBounds(keep) ? index(keep) : -1;
    for (std::size_t i = 0; i < owner_.size(); ++i) {
        if (owner_[i] == robotId && static_cast<int>(i) != keepIndex) {
            owner_[i] = -1;
            stationary_[i] = 0;
        }
    }
}

void ReservationManager::setStationary(int robotId, Int2 cell, bool stationary) {
    if (!inBounds(cell)) {
        return;
    }
    const std::size_t idx = static_cast<std::size_t>(index(cell));
    if (owner_[idx] == robotId) {
        stationary_[idx] = stationary ? 1 : 0;
    }
}

bool ReservationManager::isStationary(Int2 cell) const {
    if (!inBounds(cell)) {
        return false;
    }
    return stationary_[static_cast<std::size_t>(index(cell))] != 0;
}

bool ReservationManager::reservePath(int robotId, const std::vector<Int2>& cells) {
    for (const Int2& cell : cells) {
        if (!inBounds(cell)) {
            return false;
        }
        const int currentOwner = owner_[static_cast<std::size_t>(index(cell))];
        if (currentOwner >= 0 && currentOwner != robotId) {
            return false;
        }
    }
    for (const Int2& cell : cells) {
        owner_[static_cast<std::size_t>(index(cell))] = robotId;
    }
    return true;
}

int ReservationManager::owner(Int2 cell) const {
    if (!inBounds(cell)) {
        return -1;
    }
    return owner_[static_cast<std::size_t>(index(cell))];
}

bool ReservationManager::lockedByOther(Int2 cell, int robotId) const {
    const int currentOwner = owner(cell);
    return currentOwner >= 0 && currentOwner != robotId;
}

std::vector<Int2> ReservationManager::blockedCellsFor(int robotId) const {
    std::vector<Int2> blocked;
    for (int z = 0; z < height_; ++z) {
        for (int x = 0; x < width_; ++x) {
            const std::size_t idx = static_cast<std::size_t>(z * width_ + x);
            const int currentOwner = owner_[idx];
            if (currentOwner >= 0 && currentOwner != robotId) {
                // If stationary (picking, dropping, parked, waiting), treat as hard obstacle
                if (stationary_[idx] != 0) {
                    blocked.push_back(Int2{x, z});
                }
            }
        }
    }
    return blocked;
}

std::vector<Int2> ReservationManager::softCellsFor(int robotId) const {
    std::vector<Int2> soft;
    for (int z = 0; z < height_; ++z) {
        for (int x = 0; x < width_; ++x) {
            const std::size_t idx = static_cast<std::size_t>(z * width_ + x);
            const int currentOwner = owner_[idx];
            if (currentOwner >= 0 && currentOwner != robotId) {
                // If moving in transit, treat as soft traffic penalty so A* can detour
                if (stationary_[idx] == 0) {
                    soft.push_back(Int2{x, z});
                }
            }
        }
    }
    return soft;
}

PathResult findRobotPath(const Grid& grid,
                         Int2 start,
                         Int2 goal,
                         const std::vector<Int2>& extraBlockedCells,
                         const std::vector<Int2>& softPenaltyCells) {
    std::vector<Int2> blocked = extraBlockedCells;
    for (int z = 0; z < grid.height(); ++z) {
        for (int x = 0; x < grid.width(); ++x) {
            const Int2 cell{x, z};
            if (cell == start || cell == goal) {
                continue;
            }
            const Cell type = grid.cellAt(x, z);
            if (type == Cell::Charger || type == Cell::Bay) {
                blocked.push_back(cell);
            }
        }
    }

    // Bay approach cells are short-term loading zones. Keep them out of
    // through-routes so a robot carrying a parcel can always claim one when it
    // is ready to unload.
    for (int station = 0; station < cfg::kBayStationCount; ++station) {
        const Int2 bayAccess{cfg::kRobotBayAccessCells[station][0],
                             cfg::kRobotBayAccessCells[station][1]};
        if (bayAccess != start && bayAccess != goal) {
            blocked.push_back(bayAccess);
        }
    }

    return findPath(grid, start, goal, blocked, true, 2, softPenaltyCells, 6);
}
