// render/hud.h
// Phase 10 & 13 Digital Twin Control-Room HUD, Dashboard and Minimap.
#pragma once

#include <deque>
#include <string>
#include <vector>

#include "config.h"
#include "math_utils.h"
#include "sim/grid.h"
#include "sim/robot.h"
#include "sim/stats.h"
#include "sim/tasks.h"

enum class EventSeverity {
    Info,     // Cyan: System, navigation, status changes
    Success,  // Green: Deliveries completed, order arrivals
    Warning,  // Amber: Pick initiated, charging, order throttles
    Alert     // Red: Emergency active, broken robot, deadlock
};

struct EventLogEntry {
    double timestamp = 0.0;
    EventSeverity severity = EventSeverity::Info;
    char text[112] = {0};
};

class Hud {
public:
    Hud();

    void toggleMinimap() { minimapEnabled_ = !minimapEnabled_; }
    void setMinimapEnabled(bool enabled) { minimapEnabled_ = enabled; }
    bool minimapEnabled() const { return minimapEnabled_; }

    void toggleHelp() { helpEnabled_ = !helpEnabled_; }
    void setHelpEnabled(bool enabled) { helpEnabled_ = enabled; }
    bool helpEnabled() const { return helpEnabled_; }

    void toggleHUD() { hudEnabled_ = !hudEnabled_; }
    void setHUDEnabled(bool enabled) { hudEnabled_ = enabled; }
    bool hudEnabled() const { return hudEnabled_; }

    // Adds a timestamped event into the rolling event log
    void addEvent(double simTime, EventSeverity severity, const char* text);
    const std::deque<EventLogEntry>& eventLog() const { return eventLog_; }
    void clearEvents() { eventLog_.clear(); }

    // Renders the 3D ground highlight ring under the selected robot
    void renderSelectionRing(const Robot& selectedRobot, double timeSeconds) const;

    // Renders the top-down minimap inset in the top-right screen corner
    void renderMinimap(int screenWidth,
                       int screenHeight,
                       const Grid& grid,
                       const std::vector<Robot>& robots,
                       int selectedRobotIndex,
                       double timeSeconds) const;

    // Phase 13: Full Digital Twin Control-Room Dashboard
    void renderDashboard(int screenWidth,
                         int screenHeight,
                         double simTime,
                         double fps,
                         const char* cameraModeName,
                         int selectedRobotIndex,
                         const std::vector<Robot>& robots,
                         const Grid& grid,
                         const TaskQueue& tasks,
                         const Stats& stats,
                         bool ceilingLights,
                         bool emergencyMode,
                         bool autoOrders,
                         bool shadowsEnabled,
                         bool fogEnabled,
                         float simSpeed = 1.0f,
                         bool simPaused = false) const;

    // Legacy status HUD wrapper
    void renderStatusHUD(int screenWidth,
                         int screenHeight,
                         const char* cameraModeName,
                         int selectedRobotIndex,
                         const std::vector<Robot>& robots,
                         bool ceilingLights,
                         bool emergencyMode) const;

    // Phase 12: Renders on-screen help modal overlay (F1)
    void renderHelpOverlay(int screenWidth, int screenHeight) const;

    // Checks if a mouse click hit any robot tile on the Fleet Bar
    int getClickedFleetBarRobot(int mouseX, int mouseY, int screenWidth, int screenHeight, int robotCount) const;

private:
    void renderPanelBox(float x, float y, float w, float h,
                        const float bg[4], const float border[4]) const;
    void renderProgressBar(float x, float y, float w, float h,
                           float fraction, const float color[4]) const;
    void renderThroughputGraph(float x, float y, float w, float h,
                              const Stats& stats, double simTime) const;
    void renderRushBanner(int screenWidth, int screenHeight,
                          double simTime, const TaskQueue& tasks) const;
    void renderOrdersBoard(float x, float y, float w, float h,
                           const TaskQueue& tasks, double simTime) const;

    bool minimapEnabled_ = true; // ON by default
    bool helpEnabled_ = false;   // Toggled with F1
    bool hudEnabled_ = true;     // Toggled with H

    std::deque<EventLogEntry> eventLog_;
};
