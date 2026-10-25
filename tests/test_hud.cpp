// tests/test_hud.cpp
// Unit tests for Phase 13 Digital Twin HUD, Event Log and Throughput metrics.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "config.h"
#include "render/hud.h"
#include "sim/stats.h"

#define TEST_ASSERT(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "Assertion failed: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
        std::exit(1); \
    } \
} while (0)

void testEventLogRingBuffer() {
    Hud hud;
    hud.clearEvents();
    TEST_ASSERT(hud.eventLog().empty());

    // Add 10 events (capacity is cfg::kHudEventLogCapacity = 6)
    for (int i = 0; i < 10; ++i) {
        char msg[64];
        std::snprintf(msg, sizeof(msg), "Event #%d", i);
        hud.addEvent(static_cast<double>(i) * 2.0, EventSeverity::Info, msg);
    }

    // Must be bounded to capacity
    TEST_ASSERT(hud.eventLog().size() == static_cast<std::size_t>(cfg::kHudEventLogCapacity));

    // Oldest event must be Event #4 (10 - 6 = 4)
    TEST_ASSERT(std::strcmp(hud.eventLog().front().text, "Event #4") == 0);
    // Newest event must be Event #9
    TEST_ASSERT(std::strcmp(hud.eventLog().back().text, "Event #9") == 0);
    TEST_ASSERT(std::abs(hud.eventLog().back().timestamp - 18.0) < 1e-5);

    std::printf("[test] EventLog ring buffer capacity and eviction: PASS\n");
}

void testFleetBarClickDetection() {
    Hud hud;
    const int screenW = 1280;
    const int screenH = 720;
    const int robotCount = 6;

    const float tileW = 46.0f;
    const float tileH = 38.0f;
    const float fleetW = static_cast<float>(robotCount) * (tileW + 6.0f) + 14.0f;
    const float fleetX = 0.5f * (static_cast<float>(screenW) - fleetW);
    const float fleetY = 16.0f; // bottom margin

    // Click exactly on tile 0 center
    const int tile0MouseX = static_cast<int>(fleetX + 8.0f + 0.5f * tileW);
    const int tile0MouseY = screenH - static_cast<int>(fleetY + 6.0f + 0.5f * tileH);
    TEST_ASSERT(hud.getClickedFleetBarRobot(tile0MouseX, tile0MouseY, screenW, screenH, robotCount) == 0);

    // Click on tile 3 center
    const int tile3MouseX = static_cast<int>(fleetX + 8.0f + 3.0f * (tileW + 6.0f) + 0.5f * tileW);
    const int tile3MouseY = screenH - static_cast<int>(fleetY + 6.0f + 0.5f * tileH);
    TEST_ASSERT(hud.getClickedFleetBarRobot(tile3MouseX, tile3MouseY, screenW, screenH, robotCount) == 3);

    // Click outside fleet bar (top center of screen)
    TEST_ASSERT(hud.getClickedFleetBarRobot(640, 100, screenW, screenH, robotCount) == -1);

    // Click below fleet bar (bottom screen border)
    TEST_ASSERT(hud.getClickedFleetBarRobot(640, screenH - 5, screenW, screenH, robotCount) == -1);

    std::printf("[test] Fleet Bar coordinate mapping & hit detection: PASS\n");
}

void testRollingThroughputSampling() {
    Stats stats;
    stats.reset(0.0);
    TEST_ASSERT(stats.throughputSamples().empty());

    // Complete some tasks
    Task t1; t1.id = 1; t1.createdAt = 0.0; t1.completedAt = 5.0;
    stats.recordCompletion(t1);

    Task t2; t2.id = 2; t2.createdAt = 2.0; t2.completedAt = 8.0;
    stats.recordCompletion(t2);

    std::vector<Robot> robots(6);
    for (Robot& r : robots) {
        r.state = RobotState::Idle;
    }

    // Step simulation across 15 seconds with 1s ticks
    for (int sec = 1; sec <= 15; ++sec) {
        stats.update(static_cast<double>(sec), 1.0, robots);
    }

    TEST_ASSERT(stats.completed() == 2);
    TEST_ASSERT(!stats.throughputSamples().empty());
    TEST_ASSERT(stats.throughputSamples().back().time >= 14.0f);

    // Step to 80 seconds: old samples earlier than 20s must be pruned (60s window)
    for (int sec = 16; sec <= 80; ++sec) {
        stats.update(static_cast<double>(sec), 1.0, robots);
    }

    TEST_ASSERT(!stats.throughputSamples().empty());
    TEST_ASSERT(stats.throughputSamples().front().time >= 20.0f);

    std::printf("[test] Rolling Throughput 60s sampling and pruning: PASS\n");
}

int main() {
    std::printf("=== test_hud (Phase 13) ===\n");
    testEventLogRingBuffer();
    testFleetBarClickDetection();
    testRollingThroughputSampling();
    std::printf("All Phase 13 HUD tests PASSED.\n");
    return 0;
}
