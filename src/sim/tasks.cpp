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
#include "sim/reservation.h"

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
    task.orderId = task.id;
    task.itemIndex = 1;
    task.totalItems = 1;
    task.type = TaskType::Pick;
    task.rackCell = rackCell;
    task.level = level;
    task.accessCell = access;
    task.variant = slot.variant;
    task.status = TaskStatus::Pending;
    task.createdAt = now;
    setBayStation(task, chooseBayStation(nullptr));

    static const char* kSkus[5] = {
        "Eco-Clean Pack",
        "Alloy Rotor Assembly",
        "Thermal Flightsuit",
        "CyberGlow VR Optics",
        "Cryo-Insulin Bio-Vials",
    };
    static const char* kCustomers[4] = {
        "OmniRetail Direct",
        "Apex Logistics",
        "CyberDynamics Corp",
        "Nova Prime Fulfill",
    };
    std::snprintf(task.skuName, sizeof(task.skuName), "%s", kSkus[task.variant % 5]);
    std::snprintf(task.customerName, sizeof(task.customerName), "%s", kCustomers[task.id % 4]);

    tasks_.push_back(task);

    std::printf("[orders] #%d queued (%s): R(%d,%d,L%d) via access (%d,%d)\n",
                task.id, manual ? "manual" : "auto", rackCell.x, rackCell.z,
                level, access.x, access.z);
    std::fflush(stdout);
    return task.id;
}

int TaskQueue::enqueueSpecificPick(Grid& grid, Int2 rackCell, int level, double now, bool manual) {
    if (!grid.inBounds(rackCell.x, rackCell.z) || !grid.isRack(rackCell.x, rackCell.z)) {
        return -1;
    }
    if (!isPickable(grid, rackCell, level)) {
        return -1;
    }
    const Int2 access = grid.accessCell(rackCell.x, rackCell.z);
    if (access.x < 0) {
        return -1;
    }

    Slot& slot = grid.slot(rackCell.x, rackCell.z, level);
    slot.reserved = true;

    Task task;
    task.id = nextId_++;
    task.orderId = task.id;
    task.itemIndex = 1;
    task.totalItems = 1;
    task.type = TaskType::Pick;
    task.rackCell = rackCell;
    task.level = level;
    task.accessCell = access;
    task.variant = slot.variant;
    task.status = TaskStatus::Pending;
    task.createdAt = now;
    setBayStation(task, chooseBayStation(nullptr));

    std::snprintf(task.customerName, sizeof(task.customerName), "Direct Select Client");
    std::snprintf(task.skuName, sizeof(task.skuName), "Custom SKU #%04d", task.id);

    tasks_.push_back(task);

    std::printf("[orders] #%d queued (%s pick): R(%d,%d,L%d) via access (%d,%d)\n",
                task.id, manual ? "user click" : "specific", rackCell.x, rackCell.z,
                level, access.x, access.z);
    std::fflush(stdout);
    return task.id;
}

int TaskQueue::enqueueRushPick(Grid& grid, double now, bool manual) {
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
    std::uniform_int_distribution<int> pick(0, static_cast<int>(candidates.size()) - 1);
    const auto [rackCell, level] = candidates[pick(rng_)];
    const Int2 access = grid.accessCell(rackCell.x, rackCell.z);
    if (access.x < 0) {
        return -1;
    }

    Slot& slot = grid.slot(rackCell.x, rackCell.z, level);
    slot.reserved = true;
    slot.variant = 3;  // Prime Rush gold/purple package texture

    Task task;
    task.id = nextId_++;
    task.type = TaskType::Rush;
    task.orderId = task.id;
    task.itemIndex = 1;
    task.totalItems = 1;
    task.rackCell = rackCell;
    task.level = level;
    task.accessCell = access;
    task.variant = 3;
    task.isRush = true;
    task.slaSeconds = 25.0f;
    task.status = TaskStatus::Pending;
    task.createdAt = now;
    setBayStation(task, chooseBayStation(nullptr));
    std::snprintf(task.customerName, sizeof(task.customerName), "Apex Prime VIP");
    std::snprintf(task.skuName, sizeof(task.skuName), "Quantum Neural Core");

    tasks_.push_back(task);
    std::printf("[orders] VIP RUSH ORDER #%d queued (%s): R(%d,%d,L%d) [SLA 25.0s]\n",
                task.id, manual ? "manual" : "auto", rackCell.x, rackCell.z, level);
    std::fflush(stdout);
    return task.id;
}

int TaskQueue::enqueueInboundRestock(Grid& grid, double now, std::uint8_t variant, bool manual) {
    (void)manual;
    std::vector<std::pair<Int2, int>> candidates;
    for (const Int2& rack : grid.rackCells()) {
        for (int level = cfg::kRobotMinPickLevel; level < grid.levels(); ++level) {
            const Slot& s = grid.slot(rack.x, rack.z, level);
            if (!s.occupied && !s.reserved) {
                candidates.emplace_back(rack, level);
            }
        }
    }
    if (candidates.empty()) {
        return -1;
    }
    std::uniform_int_distribution<int> pick(0, static_cast<int>(candidates.size()) - 1);
    const auto [rackCell, level] = candidates[pick(rng_)];
    const Int2 access = grid.accessCell(rackCell.x, rackCell.z);
    if (access.x < 0) {
        return -1;
    }

    Slot& slot = grid.slot(rackCell.x, rackCell.z, level);
    slot.reserved = true;

    Task task;
    task.id = nextId_++;
    task.type = TaskType::InboundRestock;
    task.orderId = task.id;
    task.itemIndex = 1;
    task.totalItems = 1;
    task.rackCell = rackCell;
    task.level = level;
    task.accessCell = access;
    task.variant = variant;
    task.isInbound = true;
    task.isRush = false;
    task.status = TaskStatus::Pending;
    task.createdAt = now;
    setBayStation(task, chooseBayStation(nullptr));
    std::snprintf(task.customerName, sizeof(task.customerName), "Inbound Freight Logistics");
    std::snprintf(task.skuName, sizeof(task.skuName), "Bulk Replenishment Crate #%04d", task.id);

    tasks_.push_back(task);
    std::printf("[orders] INBOUND RESTOCK #%d queued: Bay station %d -> Rack (%d,%d,L%d)\n",
                task.id, task.bayStation, rackCell.x, rackCell.z, level);
    std::fflush(stdout);
    return task.id;
}

int TaskQueue::enqueueBatchOrder(Grid& grid, double now, int itemCount, bool manual) {
    (void)manual;
    itemCount = std::max(2, std::min(itemCount, 3));
    std::vector<std::pair<Int2, int>> candidates;
    for (const Int2& rack : grid.rackCells()) {
        for (int level = cfg::kRobotMinPickLevel; level < grid.levels(); ++level) {
            if (isPickable(grid, rack, level)) {
                candidates.emplace_back(rack, level);
            }
        }
    }
    if (static_cast<int>(candidates.size()) < itemCount) {
        return -1;
    }

    std::shuffle(candidates.begin(), candidates.end(), rng_);

    const int batchOrderId = nextOrderId_++;
    const int baseStation = chooseBayStation(nullptr);

    static const struct {
        const char* sku;
        std::uint8_t variant;
    } kBatchItems[3] = {
        {"CyberGlow Sensor Kit", 4},  // Electronics
        {"Cryo-Battery Pack", 6},     // Medical/Cryo
        {"Alloy Rotor Unit", 1},      // Cardboard B
    };

    for (int i = 0; i < itemCount; ++i) {
        const auto [rackCell, level] = candidates[i];
        const Int2 access = grid.accessCell(rackCell.x, rackCell.z);
        if (access.x < 0) continue;

        Slot& slot = grid.slot(rackCell.x, rackCell.z, level);
        slot.reserved = true;
        slot.variant = kBatchItems[i % 3].variant;

        Task task;
        task.id = nextId_++;
        task.type = TaskType::BatchPick;
        task.orderId = batchOrderId;
        task.itemIndex = i + 1;
        task.totalItems = itemCount;
        task.rackCell = rackCell;
        task.level = level;
        task.accessCell = access;
        task.variant = slot.variant;
        task.status = TaskStatus::Pending;
        task.createdAt = now;
        const int station = (baseStation + i) % cfg::kBayStationCount;
        setBayStation(task, station);
        std::snprintf(task.customerName, sizeof(task.customerName), "CyberDynamics Ent.");
        std::snprintf(task.skuName, sizeof(task.skuName), "%s", kBatchItems[i % 3].sku);

        tasks_.push_back(task);
    }

    std::printf("[orders] MULTI-ITEM BATCH ORDER #%d queued (%d items) for CyberDynamics\n",
                batchOrderId, itemCount);
    std::fflush(stdout);
    return batchOrderId;
}

const Task* TaskQueue::activeRushTask() const {
    for (const Task& task : tasks_) {
        if (task.isRush && (task.status == TaskStatus::Assigned ||
                            task.status == TaskStatus::Picked ||
                            task.status == TaskStatus::Pending)) {
            return &task;
        }
    }
    return nullptr;
}

int TaskQueue::chooseTaskForRobot(const Grid& grid,
                                  Task& task,
                                  const std::vector<Robot>& robots,
                                  const ReservationManager* reservations,
                                  int& pathCost) const {
    int bestRobot = -1;
    int bestCost = std::numeric_limits<int>::max();
    Int2 bestAccess = task.accessCell;

    if (task.type == TaskType::InboundRestock) {
        for (const Robot& robot : robots) {
            if (robot.state != RobotState::Idle || robot.taskId >= 0 ||
                robot.battery < cfg::kRobotLowBatteryThreshold) {
                continue;
            }
            const std::vector<Int2> blocked =
                reservations != nullptr ? reservations->blockedCellsFor(robot.id)
                                        : std::vector<Int2>{};
            const std::vector<Int2> soft =
                reservations != nullptr ? reservations->softCellsFor(robot.id)
                                        : std::vector<Int2>{};
            const PathResult route =
                findRobotPath(grid, robot.cell, task.bayAccessCell, blocked, soft);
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

    const std::vector<Int2> candidates =
        grid.accessCandidates(task.rackCell.x, task.rackCell.z);
    if (candidates.empty()) {
        return -1;
    }

    for (const Robot& robot : robots) {
        if (robot.state != RobotState::Idle || robot.taskId >= 0 ||
            robot.battery < cfg::kRobotLowBatteryThreshold) {
            continue;
        }
        const std::vector<Int2> blocked =
            reservations != nullptr ? reservations->blockedCellsFor(robot.id)
                                    : std::vector<Int2>{};
        const std::vector<Int2> soft =
            reservations != nullptr ? reservations->softCellsFor(robot.id)
                                    : std::vector<Int2>{};
        for (const Int2& access : candidates) {
            const PathResult route =
                findRobotPath(grid, robot.cell, access, blocked, soft);
            if (!route.found) {
                continue;
            }
            if (route.cost < bestCost ||
                (route.cost == bestCost && robot.id < bestRobot)) {
                bestCost = route.cost;
                bestRobot = robot.id;
                bestAccess = access;
            }
        }
    }

    if (bestRobot >= 0) {
        task.accessCell = bestAccess;
    }
    pathCost = bestCost;
    return bestRobot;
}

int TaskQueue::chooseBayStation(const ReservationManager* reservations) const {
    int bestStation = 0;
    int bestScore = std::numeric_limits<int>::max();

    for (int station = 0; station < cfg::kBayStationCount; ++station) {
        int score = 0;
        for (const Task& task : tasks_) {
            if (task.bayStation != station) {
                continue;
            }
            if (task.status == TaskStatus::Pending ||
                task.status == TaskStatus::Assigned ||
                task.status == TaskStatus::Picked) {
                ++score;
            }
        }
        if (reservations != nullptr) {
            const Int2 access{cfg::kRobotBayAccessCells[station][0],
                              cfg::kRobotBayAccessCells[station][1]};
            if (reservations->lockedByOther(access, -1)) {
                score += 100;
            }
        }
        if (score < bestScore) {
            bestScore = score;
            bestStation = station;
        }
    }
    return bestStation;
}

void TaskQueue::setBayStation(Task& task, int station) const {
    task.bayStation = std::max(0, std::min(station, cfg::kBayStationCount - 1));
    task.bayAccessCell =
        Int2{cfg::kRobotBayAccessCells[task.bayStation][0],
             cfg::kRobotBayAccessCells[task.bayStation][1]};
    task.bayCell = Int2{cfg::kRobotBayDropCells[task.bayStation][0],
                        cfg::kRobotBayDropCells[task.bayStation][1]};
}

void TaskQueue::update(double now,
                       double dt,
                       Grid& grid,
                       std::vector<Robot>& robots,
                       ReservationManager* reservations) {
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

    // Prioritize Rush tasks among pending orders
    std::stable_sort(tasks_.begin(), tasks_.end(), [](const Task& a, const Task& b) {
        if (a.status == TaskStatus::Pending && b.status == TaskStatus::Pending) {
            if (a.isRush != b.isRush) return a.isRush > b.isRush;
        }
        return false;
    });

    // Oldest pending first (with Rush prioritized). For each order, pick the idle robot whose A* route
    // to the rack access cell is shortest (not straight-line distance).
    for (Task& task : tasks_) {
        if (task.status != TaskStatus::Pending) {
            continue;
        }

        int pathCost = 0;
        const int robotId =
            chooseTaskForRobot(grid, task, robots, reservations, pathCost);
        if (robotId < 0) {
            continue;
        }
        setBayStation(task, chooseBayStation(reservations));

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

        bool assigned = false;
        if (task.type == TaskType::InboundRestock) {
            assigned = assignRestockTask(*robot, grid, task.id, task.rackCell, task.level,
                                         task.accessCell, task.bayAccessCell, task.bayCell,
                                         task.variant, reservations);
        } else {
            assigned = assignPickTask(*robot, grid, task.id, task.rackCell, task.level,
                                      task.accessCell, task.bayAccessCell, task.bayCell,
                                      reservations);
            if (assigned && task.isRush) {
                robot->isRush = true;
            }
        }
        if (!assigned) {
            continue;
        }

        task.status = TaskStatus::Assigned;
        task.robotId = robotId;
        task.assignedAt = now;
        std::printf("[dispatch] #%d (%s) -> robot #%d (%d-cell route)\n",
                    task.id, task.isRush ? "RUSH" : (task.isInbound ? "RESTOCK" : "PICK"),
                    robotId, pathCost);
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

    if (task->type != TaskType::InboundRestock) {
        Slot& slot = grid.slot(task->rackCell.x, task->rackCell.z, task->level);
        slot.occupied = false;
        slot.reserved = false;
    }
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
