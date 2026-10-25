// render/hud.h
// Phase 10 HUD and Minimap inset renderer.
//
// Minimap features:
// - Top-right corner inset with glViewport + glScissor + glClear(GL_DEPTH_BUFFER_BIT)
// - Top-down orthographic view showing racks, aisles, bays, chargers, parking
// - Robots colored by state with heading indicator
// - Robot planned paths as connecting lines
// - Selected robot pulsing highlight
// - Clean framed border
#pragma once

#include <vector>

#include "config.h"
#include "math_utils.h"
#include "sim/grid.h"
#include "sim/robot.h"

class Hud {
public:
    Hud() = default;

    void toggleMinimap() { minimapEnabled_ = !minimapEnabled_; }
    void setMinimapEnabled(bool enabled) { minimapEnabled_ = enabled; }
    bool minimapEnabled() const { return minimapEnabled_; }

    void toggleHelp() { helpEnabled_ = !helpEnabled_; }
    void setHelpEnabled(bool enabled) { helpEnabled_ = enabled; }
    bool helpEnabled() const { return helpEnabled_; }

    void toggleHUD() { hudEnabled_ = !hudEnabled_; }
    void setHUDEnabled(bool enabled) { hudEnabled_ = enabled; }
    bool hudEnabled() const { return hudEnabled_; }

    // Renders the 3D ground highlight ring under the selected robot
    void renderSelectionRing(const Robot& selectedRobot, double timeSeconds) const;

    // Renders the top-down minimap inset in the top-right screen corner
    void renderMinimap(int screenWidth,
                       int screenHeight,
                       const Grid& grid,
                       const std::vector<Robot>& robots,
                       int selectedRobotIndex,
                       double timeSeconds) const;

    // Renders camera / lighting / fleet status indicators
    void renderStatusHUD(int screenWidth,
                         int screenHeight,
                         const char* cameraModeName,
                         int selectedRobotIndex,
                         const std::vector<Robot>& robots,
                         bool ceilingLights,
                         bool emergencyMode) const;

    // Phase 12: Renders on-screen help modal overlay (F1)
    void renderHelpOverlay(int screenWidth, int screenHeight) const;

private:
    bool minimapEnabled_ = true; // ON by default to showcase the digital twin schematic
    bool helpEnabled_ = false;   // Toggled with F1 or context menu
    bool hudEnabled_ = true;     // Toggled with H
};
