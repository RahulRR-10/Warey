// tests/test_tasks.cpp
// Phase 7 checks: reservations prevent double assignment, the nearest-idle
// dispatcher assigns four robots, every queued task completes, and the stats
// module reports plausible live values.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "config.h"
#include "sim/grid.h"
#include "sim/robot.h"
#include "sim/stats.h"
#include "sim/tasks.h"

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

int slotKey(const Grid& grid, const Task& task) {
    return (task.rackCell.z * grid.width() + task.rackCell.x) * grid.levels() +
           task.level;
}

bool contains(const std::vector<int>& values, int value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

}  // namespace

int main() {
    Grid grid;
    grid.generate();

    std::vector<Robot> robots;
    for (int i = 0; i < cfg::kRobotCount; ++i) {
        Robot robot;
        const Int2 cell{cfg::kRobotSpawnCells[i][0], cfg::kRobotSpawnCells[i][1]};
        initRobot(robot, i + 1, cell, grid);
        robots.push_back(robot);
    }

    TaskQueue queue;
    queue.reset(cfg::kTaskRandomSeed, 0.0);
    queue.setAutoRate(0.0);  // deterministic initial burst for this test
    queue.setAutoEnabled(true);

    for (int i = 0; i < cfg::kRobotCount; ++i) {
        expect(queue.enqueueRandomPick(grid, 0.0) > 0, "manual test order enqueued");
    }
    expect(queue.pendingCount() == cfg::kRobotCount,
           "all initial orders are pending");
    expect(queue.activeCount() == 0, "no order is active before dispatch");

    std::vector<int> slotKeys;
    for (const Task& task : queue.tasks()) {
        slotKeys.push_back(slotKey(grid, task));
    }
    std::sort(slotKeys.begin(), slotKeys.end());
    expect(std::adjacent_find(slotKeys.begin(), slotKeys.end()) == slotKeys.end(),
           "initial orders reserve distinct slots");

    int reserved = 0;
    for (const Int2& rack : grid.rackCells()) {
        for (int level = 0; level < grid.levels(); ++level) {
            if (grid.slot(rack.x, rack.z, level).reserved) {
                ++reserved;
            }
        }
    }
    expect(reserved == cfg::kRobotCount,
           "exactly one slot reservation per pending order");

    queue.update(0.0, static_cast<double>(cfg::kSimDt), grid, robots);
    expect(queue.activeCount() == cfg::kRobotCount,
           "dispatcher assigns all four idle robots");
    expect(queue.pendingCount() == 0, "no order remains pending after dispatch");

    std::vector<int> assignedRobots;
    for (const Task& task : queue.tasks()) {
        expect(task.status == TaskStatus::Assigned, "task is assigned");
        expect(task.robotId >= 1 && task.robotId <= cfg::kRobotCount,
               "assigned robot id is valid");
        expect(!contains(assignedRobots, task.robotId),
               "one task per robot");
        assignedRobots.push_back(task.robotId);
    }

    Stats stats;
    stats.reset(0.0);
    const double dt = cfg::kSimDt;
    double now = 0.0;
    int pickedEvents = 0;
    int droppedEvents = 0;
    int failedEvents = 0;

    auto handleEvent = [&](const RobotEvent& event) {
        if (event.type == RobotEventType::Picked) {
            ++pickedEvents;
            queue.onPicked(event.taskId, grid, now);
        } else if (event.type == RobotEventType::Dropped) {
            ++droppedEvents;
            const Task* task = queue.onCompleted(event.taskId, now);
            if (task != nullptr) {
                stats.recordCompletion(*task);
            }
        } else if (event.type == RobotEventType::Failed) {
            ++failedEvents;
            queue.onFailed(event.taskId, grid, now);
        }
    };

    const int maxTicks = static_cast<int>(180.0 / dt);
    for (int tick = 0; tick < maxTicks && queue.doneCount() < cfg::kRobotCount;
         ++tick) {
        now += dt;
        for (Robot& robot : robots) {
            const RobotEvent event = updateRobot(robot, grid, static_cast<float>(dt));
            handleEvent(event);
        }
        queue.update(now, dt, grid, robots);
        stats.update(now, dt, robots);
    }

    expect(pickedEvents == cfg::kRobotCount, "every task produces one pick");
    expect(droppedEvents == cfg::kRobotCount, "every task produces one drop");
    expect(failedEvents == 0, "no task fails");
    expect(queue.doneCount() == cfg::kRobotCount, "no task is lost");
    expect(queue.activeCount() == 0, "no task remains active");
    expect(queue.pendingCount() == 0, "no task remains pending");
    expect(queue.failedCount() == 0, "no task is marked failed");

    for (const Task& task : queue.tasks()) {
        expect(task.status == TaskStatus::Done, "task status is Done");
        expect(task.completedAt >= task.createdAt, "completion time is ordered");
    }
    for (const Robot& robot : robots) {
        expect(robot.state == RobotState::Idle, "robot returns to idle");
        expect(robot.taskId == -1, "robot task id is cleared");
    }

    reserved = 0;
    for (const Int2& rack : grid.rackCells()) {
        for (int level = 0; level < grid.levels(); ++level) {
            if (grid.slot(rack.x, rack.z, level).reserved) {
                ++reserved;
            }
        }
    }
    expect(reserved == 0, "all slot reservations are released");

    expect(stats.completed() == cfg::kRobotCount, "stats count every completion");
    expect(stats.averageCompletionSeconds() > 0.0, "average completion time is positive");
    expect(stats.ordersPerMinute(now) > 0.0, "rolling order rate is positive");
    expect(stats.utilization() > 0.0, "robot utilization is positive");

    // Auto-generation smoke: no robots are needed to verify rate limiting,
    // reservations and distinct-slot selection.
    Grid autoGrid;
    autoGrid.generate();
    TaskQueue autoQueue;
    autoQueue.reset(cfg::kTaskRandomSeed + 1u, 0.0);
    autoQueue.setAutoRate(1.0);
    autoQueue.setAutoEnabled(true);
    std::vector<Robot> noRobots;
    double autoNow = 0.0;
    for (int tick = 0; tick < 300; ++tick) {
        autoNow += dt;
        autoQueue.update(autoNow, dt, autoGrid, noRobots);
    }
    expect(autoQueue.pendingCount() >= 4, "auto generator produces a steady stream");
    std::vector<int> autoKeys;
    for (const Task& task : autoQueue.tasks()) {
        autoKeys.push_back(slotKey(autoGrid, task));
    }
    std::sort(autoKeys.begin(), autoKeys.end());
    expect(std::adjacent_find(autoKeys.begin(), autoKeys.end()) == autoKeys.end(),
           "auto-generated orders never reserve the same slot twice");

    // Demonstrative Order Types: Rush, Inbound Restock, Batch
    {
        Grid demoGrid;
        demoGrid.generate();
        TaskQueue demoQueue;
        demoQueue.reset(20261025u, 0.0);
        demoQueue.setAutoRate(0.0);

        // 1. VIP Rush Order
        const int rushId = demoQueue.enqueueRushPick(demoGrid, 0.0, true);
        expect(rushId > 0, "rush order enqueued");
        const Task* rushTask = demoQueue.findTask(rushId);
        expect(rushTask != nullptr && rushTask->isRush, "rush task has isRush flag");
        expect(rushTask->slaSeconds == 25.0f, "rush task has 25s SLA");
        expect(rushTask->variant == 3, "rush task has gold/purple parcel variant 3");
        expect(demoQueue.hasActiveRush(), "queue reports active rush order");

        // 2. Inbound Restock Order
        const int restockId = demoQueue.enqueueInboundRestock(demoGrid, 0.0, 5, true);
        expect(restockId > 0, "inbound restock order enqueued");
        const Task* restockTask = demoQueue.findTask(restockId);
        expect(restockTask != nullptr && restockTask->isInbound, "restock task has isInbound flag");
        expect(restockTask->variant == 5, "restock task has crate variant 5");
        expect(demoGrid.slot(restockTask->rackCell.x, restockTask->rackCell.z, restockTask->level).reserved,
               "target empty rack slot is reserved for restock");

        // 3. Multi-Item Batch Order
        const int batchOrderId = demoQueue.enqueueBatchOrder(demoGrid, 0.0, 2, true);
        expect(batchOrderId > 0, "batch order enqueued");
        int batchItemsFound = 0;
        for (const Task& t : demoQueue.tasks()) {
            if (t.orderId == batchOrderId) {
                expect(t.type == TaskType::BatchPick, "task type is BatchPick");
                expect(t.totalItems == 2, "batch totalItems is 2");
                ++batchItemsFound;
            }
        }
        expect(batchItemsFound == 2, "batch order created 2 coordinated tasks");

        // 4. Dispatch prioritization: rush task should be assigned to first idle robot
        std::vector<Robot> demoRobots;
        for (int i = 0; i < 4; ++i) {
            Robot r;
            initRobot(r, i + 1, Int2{cfg::kRobotSpawnCells[i][0], cfg::kRobotSpawnCells[i][1]}, demoGrid);
            demoRobots.push_back(r);
        }
        demoQueue.update(1.0, dt, demoGrid, demoRobots);
        const Task* assignedRush = demoQueue.findTask(rushId);
        expect(assignedRush->status == TaskStatus::Assigned, "rush task is assigned immediately");
        expect(demoRobots[assignedRush->robotId - 1].isRush, "assigned robot inherits isRush flag");
    }

    if (failures != 0) {
        std::fprintf(stderr, "tasks tests: %d failure(s)\n", failures);
        return 1;
    }

    std::printf("tasks tests: PASS (done=%d avg=%.1fs rate=%.1f/min util=%.0f%%)\n",
                queue.doneCount(), stats.averageCompletionSeconds(),
                stats.ordersPerMinute(now), stats.utilization() * 100.0);
    return 0;
}
