// sim/tasks.cpp
// Phase 7 order generation, reservation and dispatch. The queue is deliberately
// independent of rendering and of the robot motion code: it calls the public
// A* API for distance estimates and the robot FSM only when an assignment is
// actually made.
#include "sim/tasks.h"

#include <algorithm>
#include <cstdio>
#include <limits>
#include <utility>

#include "config.h"
#include "sim/pathfinding.h"

TaskQueue::TaskQueue() {
    rng_.seed(cfg::kTaskRandomSeed);
}

void TaskQueue::reset(unsigned int seed, double now) {
    (void)now;
    tasks_.clear();
    rng_.seed(seed);
    nextId_ = 1;
    autoRate_ = cfg::kTaskAutoRatePerSecond;
    autoAccumulator_ = 0.0;
    autoEnabled_ = cfg::kTaskAutoStartEnabled;
}

void TaskQueue::setAutoRate(double ordersPerSecond) {
    autoRate_ = std::max(0.0, ordersPerSecond);
    autoAccumulator_ = 0.0;
}

bool TaskQueue::isPickable(const Grid& grid, const Int2& cell, int level) const {
    if (level < cfg::kRobotMinPickLevel || level >= grid.levels()) {
        return false;
    }
    const Slot& slot = grid.slot(cell.x, cell.z, level);
    return slot.occupied && !slot.reserved;
}

int TaskQueue::enqueueRandomPick(Grid& grid, double now, bool manual) {
    std::vector<std::pair<Int2, int>> candidates;
    for (const Int2& rack : grid.rackCells()) {
        for (int level = cfg::kRobotMinPickLevel; level < grid.levels(); ++level) {
            if (isPickable(grid, rack, level)) {
                candidates.emplace_back(rack, level);
            }
        }
    }

    if (candidates.empty()) {
        return -1;
    }

    std::uniform_int_distribution<int> pick(
        0, static_cast<int>(candidates.size()) - 1);
    const auto [rackCell, level] = candidates[pick(rng_)];
    const Int2 access = grid.accessCell(rackCell.x, rackCell.z);
    if (access.x < 0) {
        return -1;
    }

    Slot& slot = grid.slot(rackCell.x, rackCell.z, level);
    slot.reserved = true;

    Task task;
    task.id = nextId_++;
    task.rackCell = rackCell;
    task.level = level;
    task.accessCell = access;
    task.bayCell = Int2{cfg::kRobotBayDropX, cfg::kRobotBayDropZ};
    task.bayAccessCell = Int2{cfg::kRobotBayAccessX, cfg::kRobotBayAccessZ};
    task.status = TaskStatus::Pending;
    task.createdAt = now;
    tasks_.push_back(task);

    std::printf("[orders] #%d queued (%s): R(%d,%d,L%d) via access (%d,%d)\n",
                task.id, manual ? "manual" : "auto", rackCell.x, rackCell.z,
                level, access.x, access.z);
    std::fflush(stdout);
    return task.id;
}

int TaskQueue::chooseTaskForRobot(const Grid& grid,
                                  const Task& task,
                                  const std::vector<Robot>& robots,
                                  int& pathCost) const {
    int bestRobot = -1;
    int bestCost = std::numeric_limits<int>::max();

    for (const Robot& robot : robots) {
        if (robot.state != RobotState::Idle || robot.taskId >= 0) {
            continue;
        }
        const PathResult route = findPath(grid, robot.cell, task.accessCell);
        if (!route.found) {
            continue;
        }
        if (route.cost < bestCost ||
            (route.cost == bestCost && robot.id < bestRobot)) {
            bestCost = route.cost;
            bestRobot = robot.id;
        }
    }

    pathCost = bestCost;
    return bestRobot;
}

void TaskQueue::update(double now,
                       double dt,
                       Grid& grid,
                       std::vector<Robot>& robots) {
    if (autoEnabled_ && autoRate_ > 0.0) {
        autoAccumulator_ += dt;
        const double interval = 1.0 / autoRate_;
        int generated = 0;
        while (autoAccumulator_ >= interval && generated < 4) {
            autoAccumulator_ -= interval;
            if (enqueueRandomPick(grid, now) < 0) {
                autoAccumulator_ = 0.0;
                break;
            }
            ++generated;
        }
    }

    // Oldest pending first. For each order, pick the idle robot whose A* route
    // to the rack access cell is shortest (not straight-line distance).
    for (Task& task : tasks_) {
        if (task.status != TaskStatus::Pending) {
            continue;
        }

        int pathCost = 0;
        const int robotId = chooseTaskForRobot(grid, task, robots, pathCost);
        if (robotId < 0) {
            continue;
        }

        Robot* robot = nullptr;
        for (Robot& candidate : robots) {
            if (candidate.id == robotId) {
                robot = &candidate;
                break;
            }
        }
        if (robot == nullptr) {
            continue;
        }

        if (!assignPickTask(*robot, grid, task.id, task.rackCell, task.level,
                            task.accessCell, task.bayAccessCell, task.bayCell)) {
            continue;
        }

        task.status = TaskStatus::Assigned;
        task.robotId = robotId;
        task.assignedAt = now;
        std::printf("[dispatch] #%d -> robot #%d (%d-cell route)\n",
                    task.id, robotId, pathCost);
        std::fflush(stdout);
    }
}

void TaskQueue::onPicked(int taskId, Grid& grid, double now) {
    Task* task = findTask(taskId);
    if (task == nullptr) {
        return;
    }

    task->status = TaskStatus::Picked;
    task->pickedAt = now;

    Slot& slot = grid.slot(task->rackCell.x, task->rackCell.z, task->level);
    slot.occupied = false;
    slot.reserved = false;
}

const Task* TaskQueue::onCompleted(int taskId, double now) {
    Task* task = findTask(taskId);
    if (task == nullptr) {
        return nullptr;
    }

    task->status = TaskStatus::Done;
    task->completedAt = now;
    return task;
}

void TaskQueue::onFailed(int taskId, Grid& grid, double now) {
    Task* task = findTask(taskId);
    if (task == nullptr) {
        return;
    }

    task->status = TaskStatus::Failed;
    task->completedAt = now;
    releaseReservation(grid, *task);
    std::printf("[tasks] #%d FAILED\n", task->id);
    std::fflush(stdout);
}

void TaskQueue::releaseReservation(Grid& grid, const Task& task) {
    if (task.rackCell.x < 0 || task.level < 0) {
        return;
    }
    grid.slot(task.rackCell.x, task.rackCell.z, task.level).reserved = false;
}

const Task* TaskQueue::findTask(int taskId) const {
    for (const Task& task : tasks_) {
        if (task.id == taskId) {
            return &task;
        }
    }
    return nullptr;
}

Task* TaskQueue::findTask(int taskId) {
    for (Task& task : tasks_) {
        if (task.id == taskId) {
            return &task;
        }
    }
    return nullptr;
}

int TaskQueue::pendingCount() const {
    int count = 0;
    for (const Task& task : tasks_) {
        if (task.status == TaskStatus::Pending) {
            ++count;
        }
    }
    return count;
}

int TaskQueue::activeCount() const {
    int count = 0;
    for (const Task& task : tasks_) {
        if (task.status == TaskStatus::Assigned ||
            task.status == TaskStatus::Picked) {
            ++count;
        }
    }
    return count;
}

int TaskQueue::doneCount() const {
    int count = 0;
    for (const Task& task : tasks_) {
        if (task.status == TaskStatus::Done) {
            ++count;
        }
    }
    return count;
}

int TaskQueue::failedCount() const {
    int count = 0;
    for (const Task& task : tasks_) {
        if (task.status == TaskStatus::Failed) {
            ++count;
        }
    }
    return count;
}
