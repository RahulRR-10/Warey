// sim/stats.h
// Phase 7 live throughput and utilization statistics.
#pragma once

#include <deque>
#include <vector>

#include "sim/robot.h"
#include "sim/tasks.h"

struct ThroughputSample {
    float time = 0.0f;
    float ordersPerMin = 0.0f;
};

class Stats {
public:
    void reset(double now);

    // Called once per fixed tick after the fleet update.
    void update(double now, double dt, const std::vector<Robot>& robots);

    // Called once per completed task. `task.completedAt` must already be set.
    void recordCompletion(const Task& task);

    // Prints at most once per cfg::kStatsPrintIntervalSeconds.
    void maybePrint(double now);

    int completed() const { return completed_; }
    double averageCompletionSeconds() const;
    double ordersPerMinute(double now) const;
    double utilization() const;
    double simDuration(double now) const { return now >= startTime_ ? now - startTime_ : 0.0; }

    const std::vector<ThroughputSample>& throughputSamples() const { return throughputSamples_; }

private:
    int completed_ = 0;
    double totalCompletionSeconds_ = 0.0;
    std::deque<double> completionTimes_;

    double busyRobotSeconds_ = 0.0;
    double totalRobotSeconds_ = 0.0;

    double startTime_ = 0.0;
    double lastPrintTime_ = 0.0;
    double lastSampleTime_ = 0.0;

    std::vector<ThroughputSample> throughputSamples_;
};
