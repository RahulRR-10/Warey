// render/effects.cpp
// Phase 14 Visual Effects & Polish implementation.
#include "render/effects.h"

#include <GL/freeglut.h>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace {

float randomFloat(float minVal, float maxVal) {
    const float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return minVal + r * (maxVal - minVal);
}

void drawUnitBox(const Vec3& center, const Vec3& size) {
    const float hx = 0.5f * size.x;
    const float hy = 0.5f * size.y;
    const float hz = 0.5f * size.z;
    const Vec3 c = center;

    glBegin(GL_QUADS);
    // +X
    glVertex3f(c.x + hx, c.y - hy, c.z + hz);
    glVertex3f(c.x + hx, c.y - hy, c.z - hz);
    glVertex3f(c.x + hx, c.y + hy, c.z - hz);
    glVertex3f(c.x + hx, c.y + hy, c.z + hz);
    // -X
    glVertex3f(c.x - hx, c.y - hy, c.z - hz);
    glVertex3f(c.x - hx, c.y - hy, c.z + hz);
    glVertex3f(c.x - hx, c.y + hy, c.z + hz);
    glVertex3f(c.x - hx, c.y + hy, c.z - hz);
    // +Y
    glVertex3f(c.x - hx, c.y + hy, c.z + hz);
    glVertex3f(c.x + hx, c.y + hy, c.z + hz);
    glVertex3f(c.x + hx, c.y + hy, c.z - hz);
    glVertex3f(c.x - hx, c.y + hy, c.z - hz);
    // -Y
    glVertex3f(c.x - hx, c.y - hy, c.z - hz);
    glVertex3f(c.x + hx, c.y - hy, c.z - hz);
    glVertex3f(c.x + hx, c.y - hy, c.z + hz);
    glVertex3f(c.x - hx, c.y - hy, c.z + hz);
    // +Z
    glVertex3f(c.x - hx, c.y - hy, c.z + hz);
    glVertex3f(c.x + hx, c.y - hy, c.z + hz);
    glVertex3f(c.x + hx, c.y + hy, c.z + hz);
    glVertex3f(c.x - hx, c.y + hy, c.z + hz);
    // -Z
    glVertex3f(c.x + hx, c.y - hy, c.z - hz);
    glVertex3f(c.x - hx, c.y - hy, c.z - hz);
    glVertex3f(c.x - hx, c.y + hy, c.z - hz);
    glVertex3f(c.x + hx, c.y + hy, c.z - hz);
    glEnd();
}

void heatmapColor(float norm, float outColor[4]) {
    norm = std::max(0.0f, std::min(1.0f, norm));
    if (norm < 0.25f) {
        // Cold blue to cyan
        const float t = norm / 0.25f;
        outColor[0] = 0.05f;
        outColor[1] = 0.20f + 0.60f * t;
        outColor[2] = 0.85f + 0.15f * t;
    } else if (norm < 0.50f) {
        // Cyan to green
        const float t = (norm - 0.25f) / 0.25f;
        outColor[0] = 0.05f + 0.20f * t;
        outColor[1] = 0.80f + 0.20f * t;
        outColor[2] = 1.00f - 0.80f * t;
    } else if (norm < 0.75f) {
        // Green to amber
        const float t = (norm - 0.50f) / 0.25f;
        outColor[0] = 0.25f + 0.75f * t;
        outColor[1] = 1.00f - 0.15f * t;
        outColor[2] = 0.20f - 0.15f * t;
    } else {
        // Amber to hot red
        const float t = (norm - 0.75f) / 0.25f;
        outColor[0] = 1.00f;
        outColor[1] = 0.85f - 0.70f * t;
        outColor[2] = 0.05f;
    }
    outColor[3] = 0.40f * norm + 0.10f;
}

}  // namespace

EffectsManager::EffectsManager() = default;

EffectsManager::~EffectsManager() {
    shutdown();
}

void EffectsManager::initGL() {
    initProceduralTextures();
    initDustMotes();
}

void EffectsManager::shutdown() {
    if (glowTextureId_ != 0) {
        glDeleteTextures(1, &glowTextureId_);
        glowTextureId_ = 0;
    }
}

void EffectsManager::initProceduralTextures() {
    if (glowTextureId_ != 0) {
        return;
    }

    constexpr int kTexSize = 64;
    std::vector<unsigned char> texData(kTexSize * kTexSize * 4);

    for (int y = 0; y < kTexSize; ++y) {
        const float dy = (static_cast<float>(y) - 31.5f) / 31.5f;
        for (int x = 0; x < kTexSize; ++x) {
            const float dx = (static_cast<float>(x) - 31.5f) / 31.5f;
            const float dist2 = dx * dx + dy * dy;

            unsigned char alpha = 0;
            if (dist2 < 1.0f) {
                const float falloff = std::exp(-3.5f * dist2) * (1.0f - dist2);
                alpha = static_cast<unsigned char>(std::min(255.0f, falloff * 255.0f));
            }

            const int idx = (y * kTexSize + x) * 4;
            texData[idx + 0] = 255;
            texData[idx + 1] = 255;
            texData[idx + 2] = 255;
            texData[idx + 3] = alpha;
        }
    }

    glGenTextures(1, &glowTextureId_);
    glBindTexture(GL_TEXTURE_2D, glowTextureId_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kTexSize, kTexSize, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, texData.data());
    glBindTexture(GL_TEXTURE_2D, 0);
}

void EffectsManager::initDustMotes() {
    dustMotes_.clear();
    dustMotes_.reserve(cfg::kAmbientDustCount);

    for (int i = 0; i < cfg::kAmbientDustCount; ++i) {
        DustMote mote;
        mote.pos.x = randomFloat(0.5f, cfg::kWarehouseWidth - 0.5f);
        mote.pos.y = randomFloat(0.3f, cfg::kCeilingHeight - 0.5f);
        mote.pos.z = randomFloat(0.5f, cfg::kWarehouseDepth - 0.5f);

        mote.vel.x = randomFloat(-0.04f, 0.04f);
        mote.vel.y = randomFloat(-0.02f, 0.02f);
        mote.vel.z = randomFloat(-0.04f, 0.04f);

        mote.phase = randomFloat(0.0f, 2.0f * kPi);
        mote.size = randomFloat(2.0f, 3.8f);
        dustMotes_.push_back(mote);
    }
}

void EffectsManager::triggerPickSparks(const Vec3& slotPos) {
    constexpr int kCount = 35;
    for (int i = 0; i < kCount; ++i) {
        if (sparks_.size() >= static_cast<std::size_t>(cfg::kMaxDynamicSparks)) {
            sparks_.erase(sparks_.begin());
        }
        DynamicSpark s;
        s.pos = slotPos;
        s.pos.y += 0.05f;

        const float theta = randomFloat(0.0f, 2.0f * kPi);
        const float phi = randomFloat(0.2f, 1.4f);
        const float speed = randomFloat(1.5f, 3.5f);

        s.vel.x = speed * std::sin(phi) * std::cos(theta);
        s.vel.y = speed * std::cos(phi);
        s.vel.z = speed * std::sin(phi) * std::sin(theta);

        s.r = 1.0f;
        s.g = randomFloat(0.70f, 0.95f);
        s.b = randomFloat(0.20f, 0.40f);
        s.alpha = 1.0f;
        s.life = randomFloat(0.40f, 0.70f);
        s.maxLife = s.life;
        s.size = randomFloat(2.5f, 4.0f);
        sparks_.push_back(s);
    }
}

void EffectsManager::triggerDropDust(const Vec3& bayPos) {
    constexpr int kCount = 30;
    for (int i = 0; i < kCount; ++i) {
        if (sparks_.size() >= static_cast<std::size_t>(cfg::kMaxDynamicSparks)) {
            sparks_.erase(sparks_.begin());
        }
        DynamicSpark s;
        s.pos = bayPos;
        s.pos.y += cfg::kConveyorBeltY + 0.1f;

        const float theta = randomFloat(0.0f, 2.0f * kPi);
        const float speed = randomFloat(0.6f, 1.8f);

        s.vel.x = speed * std::cos(theta);
        s.vel.y = randomFloat(0.4f, 1.2f);
        s.vel.z = speed * std::sin(theta);

        // Soft cardboard dust color
        s.r = randomFloat(0.75f, 0.85f);
        s.g = randomFloat(0.65f, 0.75f);
        s.b = randomFloat(0.50f, 0.60f);
        s.alpha = 0.75f;
        s.life = randomFloat(0.60f, 1.0f);
        s.maxLife = s.life;
        s.size = randomFloat(3.0f, 5.5f);
        sparks_.push_back(s);
    }
}

void EffectsManager::triggerBrokenSparks(const Vec3& robotPos) {
    constexpr int kCount = 6;
    for (int i = 0; i < kCount; ++i) {
        if (sparks_.size() >= static_cast<std::size_t>(cfg::kMaxDynamicSparks)) {
            sparks_.erase(sparks_.begin());
        }
        DynamicSpark s;
        s.pos = robotPos;
        s.pos.y += cfg::kRobotDeckTopY + 0.05f;

        s.vel.x = randomFloat(-1.2f, 1.2f);
        s.vel.y = randomFloat(1.5f, 3.2f);
        s.vel.z = randomFloat(-1.2f, 1.2f);

        s.r = 1.0f;
        s.g = randomFloat(0.15f, 0.40f);
        s.b = 0.05f;
        s.alpha = 1.0f;
        s.life = randomFloat(0.25f, 0.50f);
        s.maxLife = s.life;
        s.size = randomFloat(2.5f, 4.0f);
        sparks_.push_back(s);
    }
}

void EffectsManager::triggerSpawnEffect(const Vec3& pos) {
    constexpr int kCount = 45;
    for (int i = 0; i < kCount; ++i) {
        if (sparks_.size() >= static_cast<std::size_t>(cfg::kMaxDynamicSparks)) {
            sparks_.erase(sparks_.begin());
        }
        DynamicSpark s;
        s.pos = pos;
        s.pos.y += 0.20f;

        const float angle = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(kCount) + randomFloat(-0.2f, 0.2f);
        const float spd = randomFloat(1.5f, 3.5f);
        s.vel.x = std::cos(angle) * spd;
        s.vel.y = randomFloat(2.0f, 4.5f);
        s.vel.z = std::sin(angle) * spd;

        s.r = randomFloat(0.15f, 0.35f);
        s.g = randomFloat(0.80f, 1.0f);
        s.b = 1.0f;
        s.alpha = 1.0f;
        s.life = randomFloat(0.50f, 0.85f);
        s.maxLife = s.life;
        s.size = randomFloat(3.0f, 5.0f);
        sparks_.push_back(s);
    }
}

void EffectsManager::triggerDespawnEffect(const Vec3& pos) {
    constexpr int kCount = 40;
    for (int i = 0; i < kCount; ++i) {
        if (sparks_.size() >= static_cast<std::size_t>(cfg::kMaxDynamicSparks)) {
            sparks_.erase(sparks_.begin());
        }
        DynamicSpark s;
        s.pos = pos;
        s.pos.y += 0.25f;

        s.vel.x = randomFloat(-1.5f, 1.5f);
        s.vel.y = randomFloat(2.5f, 5.0f);
        s.vel.z = randomFloat(-1.5f, 1.5f);

        s.r = 1.0f;
        s.g = randomFloat(0.70f, 0.95f);
        s.b = randomFloat(0.10f, 0.30f);
        s.alpha = 1.0f;
        s.life = randomFloat(0.40f, 0.75f);
        s.maxLife = s.life;
        s.size = randomFloat(3.0f, 5.5f);
        sparks_.push_back(s);
    }
}

void EffectsManager::update(float dt, const std::vector<Robot>& robots) {
    if (dt <= 0.0f) {
        return;
    }

    // 1. Update dust motes
    for (DustMote& mote : dustMotes_) {
        mote.pos += mote.vel * dt;
        mote.phase += dt * 1.5f;

        // Wrap around warehouse bounds
        if (mote.pos.x < 0.2f) mote.pos.x = cfg::kWarehouseWidth - 0.4f;
        if (mote.pos.x > cfg::kWarehouseWidth - 0.2f) mote.pos.x = 0.4f;
        if (mote.pos.y < 0.2f) mote.pos.y = cfg::kCeilingHeight - 0.4f;
        if (mote.pos.y > cfg::kCeilingHeight - 0.2f) mote.pos.y = 0.4f;
        if (mote.pos.z < 0.2f) mote.pos.z = cfg::kWarehouseDepth - 0.4f;
        if (mote.pos.z > cfg::kWarehouseDepth - 0.2f) mote.pos.z = 0.4f;
    }

    // 2. Intermittent broken sparks
    brokenSparkTimer_ += dt;
    if (brokenSparkTimer_ >= 0.12f) {
        brokenSparkTimer_ = 0.0f;
        for (const Robot& r : robots) {
            if (r.state == RobotState::Broken) {
                triggerBrokenSparks(r.pos);
            }
        }
    }

    // 3. Update dynamic sparks
    for (auto it = sparks_.begin(); it != sparks_.end();) {
        it->life -= dt;
        if (it->life <= 0.0f) {
            it = sparks_.erase(it);
            continue;
        }

        it->pos += it->vel * dt;
        it->vel.y -= 7.5f * dt; // gravity
        it->vel.x *= (1.0f - 1.2f * dt); // drag
        it->vel.z *= (1.0f - 1.2f * dt);

        if (it->pos.y < 0.03f) {
            it->pos.y = 0.03f;
            it->vel.y = -it->vel.y * 0.35f; // floor bounce
        }

        const float progress = it->life / it->maxLife;
        it->alpha = progress;
        ++it;
    }
}

void EffectsManager::applyFog(bool emergencyMode) const {
    if (!fogEnabled_) {
        glDisable(GL_FOG);
        return;
    }

    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_EXP2);
    glFogf(GL_FOG_DENSITY, cfg::kFogDensity);
    glFogfv(GL_FOG_COLOR, emergencyMode ? cfg::kFogColorEmergency : cfg::kFogColorNormal);
    glHint(GL_FOG_HINT, GL_NICEST);
}

void EffectsManager::disableFog() const {
    glDisable(GL_FOG);
}

void EffectsManager::buildShadowMatrix(const float light[4], float floorY, float mat[16]) {
    // Plane: (0, 1, 0, -floorY)
    const float dot = light[1] - floorY * light[3];

    // Col 0
    mat[0]  = dot;
    mat[1]  = 0.0f;
    mat[2]  = 0.0f;
    mat[3]  = 0.0f;

    // Col 1
    mat[4]  = -light[0];
    mat[5]  = -floorY * light[3];
    mat[6]  = -light[2];
    mat[7]  = -light[3];

    // Col 2
    mat[8]  = 0.0f;
    mat[9]  = 0.0f;
    mat[10] = dot;
    mat[11] = 0.0f;

    // Col 3
    mat[12] = light[0] * floorY;
    mat[13] = light[1] * floorY;
    mat[14] = light[2] * floorY;
    mat[15] = light[1];
}

void EffectsManager::renderFloorStencil() const {
    if (!shadowsEnabled_) {
        return;
    }

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_ALWAYS, 1, 0xFFFFFFFFu);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

    // Disable color and depth writes: only write stencil = 1 for the floor quad
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDepthMask(GL_FALSE);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);

    glBegin(GL_QUADS);
    glVertex3f(cfg::kFloorOriginX, cfg::kShadowFloorY, cfg::kFloorOriginZ);
    glVertex3f(cfg::kFloorOriginX + cfg::kFloorWidth, cfg::kShadowFloorY, cfg::kFloorOriginZ);
    glVertex3f(cfg::kFloorOriginX + cfg::kFloorWidth, cfg::kShadowFloorY, cfg::kFloorOriginZ + cfg::kFloorDepth);
    glVertex3f(cfg::kFloorOriginX, cfg::kShadowFloorY, cfg::kFloorOriginZ + cfg::kFloorDepth);
    glEnd();

    glPopAttrib();
}

void EffectsManager::renderPlanarShadows(const float lightPos[4],
                                       const std::vector<Robot>& robots) const {
    if (!shadowsEnabled_ || robots.empty()) {
        return;
    }

    float shadowMat[16];
    buildShadowMatrix(lightPos, cfg::kShadowFloorY, shadowMat);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST);
    // Only pass where floor wrote stencil = 1, and reset to 0 to prevent double-darkening
    glStencilFunc(GL_EQUAL, 1, 0xFFFFFFFFu);
    glStencilOp(GL_KEEP, GL_KEEP, GL_ZERO);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);

    glColor4fv(cfg::kShadowColor);

    glPushMatrix();
    glMultMatrixf(shadowMat);

    for (const Robot& robot : robots) {
        glPushMatrix();
        glTranslatef(robot.pos.x, robot.pos.y, robot.pos.z);
        glRotatef(radToDeg(robot.heading), 0.0f, 1.0f, 0.0f);

        // 1. Chassis shadow
        drawUnitBox({0.0f,
                     cfg::kRobotBodyBottomY + 0.5f * cfg::kRobotBodyHeight,
                     0.0f},
                    {cfg::kRobotBodyWidth, cfg::kRobotBodyHeight, cfg::kRobotBodyDepth});

        // 2. Lift platform shadow
        const float platY = clampf(robot.liftHeight, cfg::kRobotLiftMin, cfg::kRobotLiftMax);
        drawUnitBox({0.0f, platY - 0.5f * cfg::kRobotPlatformThickness, 0.0f},
                    {cfg::kRobotPlatformWidth, cfg::kRobotPlatformThickness, cfg::kRobotPlatformDepth});

        // 3. Carried box shadow
        if (robot.carrying) {
            drawUnitBox({0.0f, platY + 0.5f * cfg::kBoxSize[1], 0.0f},
                        {cfg::kBoxSize[0], cfg::kBoxSize[1], cfg::kBoxSize[2]});
        }

        glPopMatrix();
    }

    glPopMatrix();
    glPopAttrib();
}

void EffectsManager::renderTrafficHeatmap(const Grid& grid, const TrafficManager& traffic) const {
    if (!heatmapEnabled_) {
        return;
    }

    const auto& heat = traffic.heatmap();
    if (heat.empty()) {
        return;
    }

    float maxHeat = 0.05f;
    for (float h : heat) {
        if (h > maxHeat) maxHeat = h;
    }

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE); // floor quads are viewed from above
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // additive glow
    glDepthMask(GL_FALSE);

    const float cell = grid.cellSize();
    const float y = 0.018f;

    for (int z = 0; z < grid.height(); ++z) {
        for (int x = 0; x < grid.width(); ++x) {
            if (grid.isRack(x, z)) {
                continue;
            }
            const std::size_t idx = static_cast<std::size_t>(z * grid.width() + x);
            if (idx >= heat.size() || heat[idx] <= 0.02f) {
                continue;
            }

            const float norm = std::min(1.0f, heat[idx] / maxHeat);
            float color[4];
            heatmapColor(norm, color);

            const float x0 = static_cast<float>(x) * cell + 0.06f;
            const float z0 = static_cast<float>(z) * cell + 0.06f;
            const float x1 = x0 + cell - 0.12f;
            const float z1 = z0 + cell - 0.12f;

            glColor4fv(color);
            glBegin(GL_QUADS);
            glVertex3f(x0, y, z0);
            glVertex3f(x1, y, z0);
            glVertex3f(x1, y, z1);
            glVertex3f(x0, y, z1);
            glEnd();
        }
    }

    glPopAttrib();
}

void EffectsManager::renderGlowBillboards(const std::vector<Robot>& robots,
                                        const Vec3& camRight,
                                        const Vec3& camUp,
                                        double timeSeconds,
                                        bool emergencyMode) const {
    if (glowTextureId_ == 0 || robots.empty()) {
        return;
    }

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, glowTextureId_);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // additive blending
    glDepthMask(GL_FALSE);

    for (const Robot& robot : robots) {
        const float platY = clampf(robot.liftHeight, cfg::kRobotLiftMin, cfg::kRobotLiftMax);
        const float domeBaseY = platY + cfg::kRobotBeaconBaseHeight;

        // Beacon position in world space
        const float ca = std::cos(robot.heading);
        const float sa = std::sin(robot.heading);
        const float localZ = cfg::kRobotBeaconZ;

        const Vec3 beaconPos{
            robot.pos.x + localZ * sa,
            domeBaseY + cfg::kRobotBeaconDomeHeight * 0.5f,
            robot.pos.z + localZ * ca
        };

        const float pulse = 0.75f + 0.25f * std::sin(static_cast<float>(timeSeconds) * 8.0f);
        const float radius = cfg::kBeaconGlowRadius * pulse;

        // Color based on state: amber normal, red broken/low battery, green charging, rush strobe
        float r = 1.0f, g = 0.75f, b = 0.15f;
        if (emergencyMode || robot.state == RobotState::Broken || robot.battery < cfg::kRobotLowBatteryThreshold) {
            r = 1.0f; g = 0.15f; b = 0.15f;
        } else if (robot.state == RobotState::Charging) {
            r = 0.20f; g = 1.0f; b = 0.35f;
        } else if (robot.isRush) {
            if (std::sin(robot.beaconAngle * 2.0f) > 0.0f) {
                r = 0.0f; g = 0.95f; b = 1.0f; // Strobe Cyan
            } else {
                r = 1.0f; g = 0.15f; b = 0.95f; // Strobe Magenta
            }
        }

        glColor4f(r, g, b, 0.85f);

        const Vec3 p0 = beaconPos - camRight * radius - camUp * radius;
        const Vec3 p1 = beaconPos + camRight * radius - camUp * radius;
        const Vec3 p2 = beaconPos + camRight * radius + camUp * radius;
        const Vec3 p3 = beaconPos - camRight * radius + camUp * radius;

        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex3f(p0.x, p0.y, p0.z);
        glTexCoord2f(1.0f, 0.0f); glVertex3f(p1.x, p1.y, p1.z);
        glTexCoord2f(1.0f, 1.0f); glVertex3f(p2.x, p2.y, p2.z);
        glTexCoord2f(0.0f, 1.0f); glVertex3f(p3.x, p3.y, p3.z);
        glEnd();
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}

void EffectsManager::renderLightCones(const std::vector<Robot>& robots, bool emergencyMode) const {
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // additive glow
    glDepthMask(GL_FALSE);

    for (const Robot& robot : robots) {
        const float platY = clampf(robot.liftHeight, cfg::kRobotLiftMin, cfg::kRobotLiftMax);
        const float domeBaseY = platY + cfg::kRobotBeaconBaseHeight + cfg::kRobotBeaconDomeHeight * 0.5f;

        const float ca = std::cos(robot.heading);
        const float sa = std::sin(robot.heading);
        const float localZ = cfg::kRobotBeaconZ;

        const Vec3 apex{
            robot.pos.x + localZ * sa,
            domeBaseY,
            robot.pos.z + localZ * ca
        };

        // Sweep angle combines robot heading and rotating beacon vane angle
        const float sweepAngle = robot.heading + robot.beaconAngle;
        const Vec3 forwardDir{std::sin(sweepAngle), -0.05f, std::cos(sweepAngle)};
        const Vec3 baseCenter = apex + forwardDir * cfg::kLightConeLength;

        // Orthogonal vectors for cone base
        const Vec3 baseUp{0.0f, 1.0f, 0.0f};
        const Vec3 baseRight = normalize(cross(forwardDir, baseUp));

        float r = 1.0f, g = 0.70f, b = 0.15f;
        if (emergencyMode || robot.state == RobotState::Broken || robot.battery < cfg::kRobotLowBatteryThreshold) {
            r = 1.0f; g = 0.15f; b = 0.15f;
        } else if (robot.state == RobotState::Charging) {
            r = 0.20f; g = 1.0f; b = 0.35f;
        } else if (robot.isRush) {
            if (std::sin(robot.beaconAngle * 2.0f) > 0.0f) {
                r = 0.0f; g = 0.95f; b = 1.0f;
            } else {
                r = 1.0f; g = 0.15f; b = 0.95f;
            }
        }

        constexpr int kSegments = 16;
        glBegin(GL_TRIANGLE_FAN);
        // Apex vertex
        glColor4f(r, g, b, cfg::kLightConeAlpha);
        glVertex3f(apex.x, apex.y, apex.z);

        // Base vertices with fade to 0 alpha
        for (int i = 0; i <= kSegments; ++i) {
            const float theta = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(kSegments);
            const Vec3 circleOffset = (baseRight * std::cos(theta) + baseUp * std::sin(theta)) * cfg::kLightConeBaseRadius;
            const Vec3 p = baseCenter + circleOffset;
            glColor4f(r * 0.6f, g * 0.5f, b * 0.1f, 0.0f);
            glVertex3f(p.x, p.y, p.z);
        }
        glEnd();
    }
}

void EffectsManager::renderDustParticles() const {
    if (dustMotes_.empty()) {
        return;
    }

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);

    glPointSize(2.4f);
    glBegin(GL_POINTS);
    for (const DustMote& mote : dustMotes_) {
        const float shimmer = 0.20f + 0.15f * std::sin(mote.phase);
        glColor4f(0.85f, 0.90f, 0.98f, shimmer);
        glVertex3f(mote.pos.x, mote.pos.y, mote.pos.z);
    }
    glEnd();
    glPointSize(1.0f);
}

void EffectsManager::renderDynamicSparks() const {
    if (sparks_.empty()) {
        return;
    }

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);

    glPointSize(3.2f);
    glBegin(GL_POINTS);
    for (const DynamicSpark& s : sparks_) {
        glColor4f(s.r, s.g, s.b, s.alpha);
        glVertex3f(s.pos.x, s.pos.y, s.pos.z);
    }
    glEnd();
    glPointSize(1.0f);
}

void EffectsManager::renderTransparentPass(const std::vector<Robot>& robots,
                                         double timeSeconds,
                                         bool emergencyMode) const {
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);

    // Extract camera right & up vectors from ModelView matrix for billboards
    float mv[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    const Vec3 camRight{mv[0], mv[4], mv[8]};
    const Vec3 camUp{mv[1], mv[5], mv[9]};

    // 1. Rotating volumetric light cones
    renderLightCones(robots, emergencyMode);

    // 2. Beacon additive glow billboards
    renderGlowBillboards(robots, camRight, camUp, timeSeconds, emergencyMode);

    // 3. Ambient dust motes floating in lighting shafts
    renderDustParticles();

    // 4. Dynamic spark bursts & dust puffs
    renderDynamicSparks();

    glPopAttrib();
}
