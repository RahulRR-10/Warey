// render/lighting.h
// Phase 9 warehouse lighting system.
//
// Light budget (fixed-function limit is 8 lights):
// - GL_LIGHT0: Directional dim key light (overhead global fill)
// - GL_LIGHT1: Warm positional light above warehouse center
// - GL_LIGHT2 - GL_LIGHT6: Headlights for nearest robots with hysteresis
// - GL_LIGHT7: Rotating amber beacon sweep light on closest robot (or 6th headlight)
#pragma once

#include <vector>

#include "config.h"
#include "math_utils.h"
#include "sim/robot.h"

struct HeadlightSlot {
    int robotId = -1;
    float currentIntensity = 0.0f; // 0.0 to 1.0 (fade-in / fade-out without pop)
    float targetIntensity = 0.0f;
    int pendingRobotId = -1;
};

class LightManager {
public:
    LightManager();

    // Initializes OpenGL lighting state, ambient models and materials.
    void initGL();

    // Updates and applies all active lights. Must be called immediately AFTER
    // applying the camera view matrix every frame.
    void apply(const Vec3& cameraEye, const std::vector<Robot>& robots, double dt);

    void toggleCeilingLights();
    void setCeilingLights(bool enabled);
    bool ceilingLights() const { return ceilingLights_; }

    void toggleEmergencyMode();
    void setEmergencyMode(bool enabled);
    bool emergencyMode() const { return emergencyMode_; }

    // Material helpers per object type
    static void applySteelMaterial();
    static void applyCardboardMaterial();
    static void applyGlossyPaintMaterial();
    static void applyFloorMaterial();
    static void applyDefaultMaterial();

    // Query active state
    int assignedHeadlightCount() const;
    const std::vector<int>& assignedRobotIds() const { return cachedAssignedIds_; }

private:
    void updateAssignments(const Vec3& cameraEye, const std::vector<Robot>& robots, double dt);
    void applyKeyLight();
    void applyCenterLight();
    void applyHeadlight(int lightIndex, const Robot& robot, float intensity);
    void applyBeaconSweep(int lightIndex, const Robot& robot);

    bool ceilingLights_ = true;
    bool emergencyMode_ = false;

    // Up to 6 spotlight slots: GL_LIGHT2 to GL_LIGHT7
    static constexpr int kMaxSlots = 6;
    HeadlightSlot slots_[kMaxSlots];
    std::vector<int> cachedAssignedIds_;
    int nearestRobotId_ = -1;
};
