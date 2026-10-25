// sim/tasks.h
// Phase 7 order queue, inventory reservations and nearest-idle-robot
// dispatcher. The queue owns task lifecycle state; Grid owns slot occupancy.
#pragma once

#include <cstdint>
#include <random>
#include <vector>

#include "sim/grid.h"
#include "sim/robot.h"

class ReservationManager;

enum class TaskType : std::uint8_t {
    Pick,
    Rush,
    InboundRestock,
    BatchPick,
};

enum class TaskStatus : std::uint8_t {
    Pending,
    Assigned,
    Picked,
    Done,
    Failed,
};

struct Task {
    int id = -1;
    TaskType type = TaskType::Pick;
    int orderId = -1;           // Shared order id for multi-item batches
    int itemIndex = 1;          // 1-based (e.g. 1 of 2)
    int totalItems = 1;         // Total items in batch order
    Int2 rackCell{-1, -1};
    int level = -1;
    Int2 accessCell{-1, -1};
    Int2 bayCell{-1, -1};       // conveyor drop cell (or pick cell for Inbound)
    Int2 bayAccessCell{-1, -1}; // aisle cell where the robot stops
    int bayStation = 0;

    TaskStatus status = TaskStatus::Pending;
    int robotId = -1;
    double createdAt = 0.0;
    double assignedAt = 0.0;
    double pickedAt = 0.0;
    double completedAt = 0.0;

    std::uint8_t variant = 0;   // 0..6 selects package texture
    float slaSeconds = 0.0f;    // e.g. 25.0s for Rush
    bool isRush = false;
    bool isInbound = false;
    char skuName[48] = {0};
    char customerName[48] = {0};
};

// A queue of pick orders plus the auto-order generator. `update()` is called
// once per fixed simulation tick; it generates orders at the configured rate
// and assigns pending orders to the nearest idle robot by A* path length.
class TaskQueue {
public:
    TaskQueue();

    void reset(unsigned int seed, double now);
    void setAutoEnabled(bool enabled) { autoEnabled_ = enabled; }
    bool autoEnabled() const { return autoEnabled_; }
    void setAutoRate(double ordersPerSecond);
    double autoRate() const { return autoRate_; }

    // Enqueues a random occupied, unreserved, pickable slot. The slot is
    // reserved immediately so a second order cannot select it. Returns the new
    // task id, or -1 when no stock is available.
    int enqueueRandomPick(Grid& grid, double now, bool manual = false);

    // Enqueues a pick order for a specific rack slot if valid, occupied and unreserved.
    // Returns taskId on success, or -1 if invalid, unpickable or already reserved.
    int enqueueSpecificPick(Grid& grid, Int2 rackCell, int level, double now, bool manual = true);

    // Enqueues a priority VIP Prime 1-Hour Rush order
    int enqueueRushPick(Grid& grid, double now, bool manual = true);

    // Enqueues an inbound restocking order (unloads box at conveyor bay, carries & places in empty rack slot)
    int enqueueInboundRestock(Grid& grid, double now, std::uint8_t variant = 5, bool manual = true);

    // Enqueues a multi-item customer batch order (2 or 3 items from different racks consolidated at bay)
    int enqueueBatchOrder(Grid& grid, double now, int itemCount = 2, bool manual = true);

    const Task* activeRushTask() const;
    bool hasActiveRush() const { return activeRushTask() != nullptr; }

    void update(double now,
                double dt,
                Grid& grid,
                std::vector<Robot>& robots,
                ReservationManager* reservations = nullptr);

    // Lifecycle hooks called from the app when a robot event arrives.
    void onPicked(int taskId, Grid& grid, double now);
    const Task* onCompleted(int taskId, double now);
    void onFailed(int taskId, Grid& grid, double now);

    const Task* findTask(int taskId) const;
    Task* findTask(int taskId);
    const std::vector<Task>& tasks() const { return tasks_; }

    int pendingCount() const;
    int activeCount() const;  // assigned + picked
    int doneCount() const;
    int failedCount() const;

private:
    bool isPickable(const Grid& grid, const Int2& cell, int level) const;
    int chooseTaskForRobot(const Grid& grid,
                           Task& task,
                           const std::vector<Robot>& robots,
                           const ReservationManager* reservations,
                           int& pathCost) const;
    int chooseBayStation(const ReservationManager* reservations) const;
    void setBayStation(Task& task, int station) const;
    void releaseReservation(Grid& grid, const Task& task);

    std::vector<Task> tasks_;
    std::mt19937 rng_;
    int nextId_ = 1;
    int nextOrderId_ = 101;
    double autoRate_ = 0.10;  // orders per second
    double autoAccumulator_ = 0.0;
    bool autoEnabled_ = true;
};
