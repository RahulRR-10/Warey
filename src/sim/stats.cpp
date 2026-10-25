// sim/stats.cpp
// Phase 7 throughput, completion-time and robot-utilization metrics.
#include "sim/stats.h"

#include <algorithm>
#include <cstdio>

#include "config.h"

void Stats::reset(double now) {
    completed_ = 0;
    totalCompletionSeconds_ = 0.0;
    completionTimes_.clear();
    throughputSamples_.clear();
    busyRobotSeconds_ = 0.0;
    totalRobotSeconds_ = 0.0;
    startTime_ = now;
    lastPrintTime_ = now;
    lastSampleTime_ = now;
}

void Stats::update(double now, double dt, const std::vector<Robot>& robots) {
    const double cutoff = now - cfg::kStatsWindowSeconds;
    while (!completionTimes_.empty() && completionTimes_.front() < cutoff) {
        completionTimes_.pop_front();
    }

    // Sample throughput at regular 1s intervals for the rolling HUD graph
    if (now - lastSampleTime_ >= 1.0 || throughputSamples_.empty()) {
        lastSampleTime_ = now;
        ThroughputSample sample;
        sample.time = static_cast<float>(now);
        sample.ordersPerMin = static_cast<float>(ordersPerMinute(now));
        throughputSamples_.push_back(sample);

        // Keep last 60 seconds
        const float sampleCutoff = static_cast<float>(now - cfg::kHudGraphWindowSeconds);
        while (throughputSamples_.size() > 1 && throughputSamples_.front().time < sampleCutoff) {
            throughputSamples_.erase(throughputSamples_.begin());
        }
    }

    if (robots.empty() || dt <= 0.0) {
        return;
    }

    int busy = 0;
    for (const Robot& robot : robots) {
        if (robot.state != RobotState::Idle && robot.state != RobotState::Broken) {
            ++busy;
        }
    }

    totalRobotSeconds_ += dt * static_cast<double>(robots.size());
    busyRobotSeconds_ += dt * static_cast<double>(busy);
}

void Stats::recordCompletion(const Task& task) {
    ++completed_;
    const double duration = std::max(0.0, task.completedAt - task.createdAt);
    totalCompletionSeconds_ += duration;
    completionTimes_.push_back(task.completedAt);
}

double Stats::averageCompletionSeconds() const {
    if (completed_ == 0) {
        return 0.0;
    }
    return totalCompletionSeconds_ / static_cast<double>(completed_);
}

double Stats::ordersPerMinute(double now) const {
    const double elapsed = std::max(0.0, now - startTime_);
    const double window =
        std::min(static_cast<double>(cfg::kStatsWindowSeconds), elapsed);
    if (window <= 1.0e-6 || completionTimes_.empty()) {
        return 0.0;
    }
    return static_cast<double>(completionTimes_.size()) * 60.0 / window;
}

double Stats::utilization() const {
    if (totalRobotSeconds_ <= 1.0e-9) {
        return 0.0;
    }
    return busyRobotSeconds_ / totalRobotSeconds_;
}

void Stats::maybePrint(double now) {
    if (now - lastPrintTime_ < cfg::kStatsPrintIntervalSeconds) {
        return;
    }
    lastPrintTime_ = now;

    std::printf("[stats] t=%6.1fs | done %3d | avg %5.1fs | "
                "%5.1f orders/min | util %3.0f%%\n",
                now, completed_, averageCompletionSeconds(),
                ordersPerMinute(now), utilization() * 100.0);
    std::fflush(stdout);
}
