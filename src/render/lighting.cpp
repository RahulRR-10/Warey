// render/lighting.cpp
#include "render/lighting.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#ifndef GL_LIGHT_MODEL_COLOR_CONTROL
#define GL_LIGHT_MODEL_COLOR_CONTROL 0x81F8
#endif
#ifndef GL_SEPARATE_SPECULAR_COLOR
#define GL_SEPARATE_SPECULAR_COLOR 0x81FA
#endif

LightManager::LightManager() {
    for (int i = 0; i < kMaxSlots; ++i) {
        slots_[i].robotId = -1;
        slots_[i].currentIntensity = 0.0f;
        slots_[i].targetIntensity = 0.0f;
        slots_[i].pendingRobotId = -1;
    }
}

void LightManager::initGL() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);

    // OpenGL 1.2 separate specular: specular highlights add over textures
    glLightModeli(GL_LIGHT_MODEL_COLOR_CONTROL, GL_SEPARATE_SPECULAR_COLOR);
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE);

    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);

    applyDefaultMaterial();
}

void LightManager::toggleCeilingLights() {
    setCeilingLights(!ceilingLights_);
}

void LightManager::setCeilingLights(bool enabled) {
    ceilingLights_ = enabled;
    std::printf("[lighting] ceiling lights %s\n", ceilingLights_ ? "ON" : "OFF");
    std::fflush(stdout);
}

void LightManager::toggleEmergencyMode() {
    setEmergencyMode(!emergencyMode_);
}

void LightManager::setEmergencyMode(bool enabled) {
    emergencyMode_ = enabled;
    std::printf("[lighting] emergency mode %s\n", emergencyMode_ ? "ACTIVE" : "OFF");
    std::fflush(stdout);
}

void LightManager::applySteelMaterial() {
    glMaterialfv(GL_FRONT, GL_SPECULAR, cfg::kMaterialSteelSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, cfg::kMaterialSteelShininess);
}

void LightManager::applyCardboardMaterial() {
    glMaterialfv(GL_FRONT, GL_SPECULAR, cfg::kMaterialCardboardSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, cfg::kMaterialCardboardShininess);
}

void LightManager::applyGlossyPaintMaterial() {
    glMaterialfv(GL_FRONT, GL_SPECULAR, cfg::kMaterialPaintSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, cfg::kMaterialPaintShininess);
}

void LightManager::applyFloorMaterial() {
    glMaterialfv(GL_FRONT, GL_SPECULAR, cfg::kMaterialFloorSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, cfg::kMaterialFloorShininess);
}

void LightManager::applyDefaultMaterial() {
    glMaterialfv(GL_FRONT, GL_SPECULAR, cfg::kMaterialSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, cfg::kMaterialShininess);
}

int LightManager::assignedHeadlightCount() const {
    int count = 0;
    for (int i = 0; i < kMaxSlots; ++i) {
        if (slots_[i].robotId >= 0 && slots_[i].currentIntensity > 0.05f) {
            ++count;
        }
    }
    return count;
}

void LightManager::applyKeyLight() {
    glLightfv(GL_LIGHT0, GL_POSITION, cfg::kKeyLightPosition);

    if (emergencyMode_) {
        glLightfv(GL_LIGHT0, GL_DIFFUSE, cfg::kKeyLightEmergency);
        glLightfv(GL_LIGHT0, GL_SPECULAR, cfg::kKeyLightSpecular);
    } else if (!ceilingLights_) {
        glLightfv(GL_LIGHT0, GL_DIFFUSE, cfg::kKeyLightOffDiffuse);
        static const float kDimSpec[4] = {0.05f, 0.05f, 0.05f, 1.0f};
        glLightfv(GL_LIGHT0, GL_SPECULAR, kDimSpec);
    } else {
        glLightfv(GL_LIGHT0, GL_DIFFUSE, cfg::kKeyLightDiffuse);
        glLightfv(GL_LIGHT0, GL_SPECULAR, cfg::kKeyLightSpecular);
    }
}

void LightManager::applyCenterLight() {
    const float pos[4] = {
        cfg::kWarehouseCenterX,
        cfg::kCeilingHeight - 0.5f,
        cfg::kWarehouseCenterZ,
        1.0f,
    };
    glLightfv(GL_LIGHT1, GL_POSITION, pos);
    glLightf(GL_LIGHT1, GL_CONSTANT_ATTENUATION, cfg::kCenterLightAttenuationConst);
    glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, cfg::kCenterLightAttenuationLinear);
    glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, cfg::kCenterLightAttenuationQuad);

    if (emergencyMode_) {
        glLightfv(GL_LIGHT1, GL_DIFFUSE, cfg::kCenterLightEmergency);
        static const float kRedSpec[4] = {0.35f, 0.05f, 0.05f, 1.0f};
        glLightfv(GL_LIGHT1, GL_SPECULAR, kRedSpec);
    } else if (!ceilingLights_) {
        static const float kZero[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        glLightfv(GL_LIGHT1, GL_DIFFUSE, kZero);
        glLightfv(GL_LIGHT1, GL_SPECULAR, kZero);
    } else {
        glLightfv(GL_LIGHT1, GL_DIFFUSE, cfg::kCenterLightDiffuse);
        glLightfv(GL_LIGHT1, GL_SPECULAR, cfg::kCenterLightSpecular);
    }
}

void LightManager::applyHeadlight(int slotIndex, const Robot& robot, float intensity) {
    const GLenum light = static_cast<GLenum>(GL_LIGHT2 + slotIndex);

    const float x = robot.pos.x + cfg::kHeadlightOffsetZ * std::sin(robot.heading);
    const float y = robot.pos.y + cfg::kHeadlightOffsetY;
    const float z = robot.pos.z + cfg::kHeadlightOffsetZ * std::cos(robot.heading);
    const float pos[4] = {x, y, z, 1.0f};

    const float pitchRad = degToRad(cfg::kHeadlightPitchDeg);
    const float cosP = std::cos(pitchRad);
    const float sinP = std::sin(pitchRad);
    const float dir[3] = {
        cosP * std::sin(robot.heading),
        sinP,
        cosP * std::cos(robot.heading),
    };

    const float diff[4] = {
        cfg::kHeadlightDiffuse[0] * intensity,
        cfg::kHeadlightDiffuse[1] * intensity,
        cfg::kHeadlightDiffuse[2] * intensity,
        1.0f,
    };
    const float spec[4] = {
        cfg::kHeadlightSpecular[0] * intensity,
        cfg::kHeadlightSpecular[1] * intensity,
        cfg::kHeadlightSpecular[2] * intensity,
        1.0f,
    };

    glEnable(light);
    glLightfv(light, GL_POSITION, pos);
    glLightfv(light, GL_SPOT_DIRECTION, dir);
    glLightf(light, GL_SPOT_CUTOFF, cfg::kHeadlightCutoffDeg);
    glLightf(light, GL_SPOT_EXPONENT, cfg::kHeadlightExponent);
    glLightf(light, GL_CONSTANT_ATTENUATION, cfg::kHeadlightAttenuationConst);
    glLightf(light, GL_LINEAR_ATTENUATION, cfg::kHeadlightAttenuationLinear);
    glLightf(light, GL_QUADRATIC_ATTENUATION, cfg::kHeadlightAttenuationQuad);
    glLightfv(light, GL_DIFFUSE, diff);
    glLightfv(light, GL_SPECULAR, spec);
}

void LightManager::applyBeaconSweep(int slotIndex, const Robot& robot) {
    const GLenum light = static_cast<GLenum>(GL_LIGHT2 + slotIndex);

    const float platformY = clampf(robot.liftHeight, cfg::kRobotLiftMin, cfg::kRobotLiftMax);
    const float domeBaseY = platformY + cfg::kRobotBeaconBaseHeight + 0.05f;

    const float x = robot.pos.x + cfg::kRobotBeaconZ * std::sin(robot.heading);
    const float y = robot.pos.y + domeBaseY;
    const float z = robot.pos.z + cfg::kRobotBeaconZ * std::cos(robot.heading);
    const float pos[4] = {x, y, z, 1.0f};

    const float dir[3] = {
        std::cos(robot.beaconAngle),
        -0.22f,
        std::sin(robot.beaconAngle),
    };

    glEnable(light);
    glLightfv(light, GL_POSITION, pos);
    glLightfv(light, GL_SPOT_DIRECTION, dir);
    glLightf(light, GL_SPOT_CUTOFF, cfg::kBeaconSweepCutoffDeg);
    glLightf(light, GL_SPOT_EXPONENT, cfg::kBeaconSweepExponent);
    glLightf(light, GL_CONSTANT_ATTENUATION, 1.0f);
    glLightf(light, GL_LINEAR_ATTENUATION, 0.08f);
    glLightf(light, GL_QUADRATIC_ATTENUATION, 0.02f);
    glLightfv(light, GL_DIFFUSE, cfg::kBeaconSweepDiffuse);
    glLightfv(light, GL_SPECULAR, cfg::kBeaconSweepSpecular);
}

void LightManager::updateAssignments(const Vec3& cameraEye, const std::vector<Robot>& robots, double dt) {
    if (robots.empty()) {
        for (int i = 0; i < kMaxSlots; ++i) {
            slots_[i].robotId = -1;
            slots_[i].currentIntensity = 0.0f;
            slots_[i].targetIntensity = 0.0f;
            slots_[i].pendingRobotId = -1;
            glDisable(static_cast<GLenum>(GL_LIGHT2 + i));
        }
        cachedAssignedIds_.clear();
        nearestRobotId_ = -1;
        return;
    }

    struct Candidate {
        int id;
        float dist;
    };
    std::vector<Candidate> candidates;
    candidates.reserve(robots.size());
    for (const Robot& r : robots) {
        const float d = length(r.pos - cameraEye);
        candidates.push_back({r.id, d});
    }
    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.dist < b.dist;
    });

    nearestRobotId_ = candidates.empty() ? -1 : candidates.front().id;

    auto getCandidateDist = [&](int id) -> float {
        for (const auto& c : candidates) {
            if (c.id == id) return c.dist;
        }
        return 1.0e9f;
    };

    auto isRobotAssigned = [&](int id) -> bool {
        for (int i = 0; i < kMaxSlots; ++i) {
            if (slots_[i].robotId == id || slots_[i].pendingRobotId == id) {
                return true;
            }
        }
        return false;
    };

    // First: fill empty slots
    for (int i = 0; i < kMaxSlots; ++i) {
        if (slots_[i].robotId < 0 && slots_[i].pendingRobotId < 0) {
            for (const auto& c : candidates) {
                if (!isRobotAssigned(c.id)) {
                    slots_[i].robotId = c.id;
                    slots_[i].targetIntensity = 1.0f;
                    slots_[i].currentIntensity = 0.0f;
                    break;
                }
            }
        }
    }

    // Second: check hysteresis replacement
    for (const auto& c : candidates) {
        if (isRobotAssigned(c.id)) {
            continue;
        }

        int worstSlot = -1;
        float worstDist = -1.0f;
        for (int i = 0; i < kMaxSlots; ++i) {
            if (slots_[i].pendingRobotId >= 0) {
                continue;
            }
            const float slotDist = getCandidateDist(slots_[i].robotId);
            if (slotDist > worstDist) {
                worstDist = slotDist;
                worstSlot = i;
            }
        }

        if (worstSlot >= 0 && (c.dist + cfg::kHeadlightHysteresisMargin < worstDist)) {
            slots_[worstSlot].pendingRobotId = c.id;
            slots_[worstSlot].targetIntensity = 0.0f;
        }
    }

    // Third: advance intensity fading
    const float fadeStep = (cfg::kHeadlightFadeSeconds > 1e-4f)
                               ? static_cast<float>(dt) / cfg::kHeadlightFadeSeconds
                               : 1.0f;

    cachedAssignedIds_.clear();
    for (int i = 0; i < kMaxSlots; ++i) {
        HeadlightSlot& slot = slots_[i];
        if (slot.robotId < 0 && slot.pendingRobotId < 0) {
            slot.currentIntensity = 0.0f;
            continue;
        }

        if (slot.targetIntensity > slot.currentIntensity) {
            slot.currentIntensity = std::min(slot.targetIntensity, slot.currentIntensity + fadeStep);
        } else if (slot.targetIntensity < slot.currentIntensity) {
            slot.currentIntensity = std::max(slot.targetIntensity, slot.currentIntensity - fadeStep);
        }

        if (slot.currentIntensity <= 0.001f && slot.pendingRobotId >= 0) {
            slot.robotId = slot.pendingRobotId;
            slot.pendingRobotId = -1;
            slot.targetIntensity = 1.0f;
        }

        if (slot.robotId >= 0 && slot.currentIntensity > 0.05f) {
            cachedAssignedIds_.push_back(slot.robotId);
        }
    }
}

void LightManager::apply(const Vec3& cameraEye, const std::vector<Robot>& robots, double dt) {
    if (emergencyMode_) {
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, cfg::kAmbientLightEmergency);
    } else if (!ceilingLights_) {
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, cfg::kAmbientLightCeilingOff);
    } else {
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, cfg::kAmbientLight);
    }

    applyKeyLight();
    applyCenterLight();

    updateAssignments(cameraEye, robots, dt);

    auto findRobot = [&](int id) -> const Robot* {
        for (const Robot& r : robots) {
            if (r.id == id) return &r;
        }
        return nullptr;
    };

    const bool enableBeaconSweep = (robots.size() <= 6);

    for (int i = 0; i < kMaxSlots; ++i) {
        const GLenum light = static_cast<GLenum>(GL_LIGHT2 + i);
        const HeadlightSlot& slot = slots_[i];

        if (slot.robotId < 0 || slot.currentIntensity <= 0.001f) {
            glDisable(light);
            continue;
        }

        const Robot* robot = findRobot(slot.robotId);
        if (robot == nullptr) {
            glDisable(light);
            continue;
        }

        if (enableBeaconSweep && i == kMaxSlots - 1) {
            applyBeaconSweep(i, *robot);
        } else {
            applyHeadlight(i, *robot, slot.currentIntensity);
        }
    }
}
