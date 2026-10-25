// render/effects.h
// Phase 14 Visual Effects & Polish:
// - Planar shadows with stencil (prevents double-darkening)
// - Atmospheric fog (GL_EXP2, emergency tint)
// - Beacon glow billboards (camera-facing additive radial glow)
// - Sweeping volumetric light cones for rotating beacons
// - Ambient dust motes floating in warehouse light shafts
// - Dynamic spark bursts on picks, dust puffs on drops, and broken robot smoke
// - Traffic heatmap visualization on warehouse floor
#pragma once

#include <vector>

#include "config.h"
#include "math_utils.h"
#include "sim/grid.h"
#include "sim/robot.h"
#include "sim/traffic.h"

struct DustMote {
    Vec3 pos;
    Vec3 vel;
    float phase = 0.0f;
    float size = 2.0f;
};

struct DynamicSpark {
    Vec3 pos;
    Vec3 vel;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float alpha = 1.0f;
    float life = 0.0f;
    float maxLife = 0.5f;
    float size = 2.5f;
};

class EffectsManager {
public:
    EffectsManager();
    ~EffectsManager();

    // Initializes textures, particle pools, and OpenGL state
    void initGL();
    void shutdown();

    // Effect toggles
    void toggleShadows() { shadowsEnabled_ = !shadowsEnabled_; }
    void setShadowsEnabled(bool enabled) { shadowsEnabled_ = enabled; }
    bool shadowsEnabled() const { return shadowsEnabled_; }

    void toggleFog() { fogEnabled_ = !fogEnabled_; }
    void setFogEnabled(bool enabled) { fogEnabled_ = enabled; }
    bool fogEnabled() const { return fogEnabled_; }

    void toggleHeatmap() { heatmapEnabled_ = !heatmapEnabled_; }
    void setHeatmapEnabled(bool enabled) { heatmapEnabled_ = enabled; }
    bool heatmapEnabled() const { return heatmapEnabled_; }

    // Particle emitters
    void triggerPickSparks(const Vec3& slotPos);
    void triggerDropDust(const Vec3& bayPos);
    void triggerBrokenSparks(const Vec3& robotPos);
    void triggerSpawnEffect(const Vec3& pos);
    void triggerDespawnEffect(const Vec3& pos);

    // Frame update for dust motes and dynamic sparks
    void update(float dt, const std::vector<Robot>& robots);

    // Fog configuration
    void applyFog(bool emergencyMode) const;
    void disableFog() const;

    // Floor stencil receiver pass
    void renderFloorStencil() const;

    // Planar shadows pass (with stencil test to avoid double-darkening)
    void renderPlanarShadows(const float lightPos[4],
                             const std::vector<Robot>& robots) const;

    // Floor traffic heatmap overlay (key G)
    void renderTrafficHeatmap(const Grid& grid, const TrafficManager& traffic) const;

    // Transparent effects pass (billboards, light cones, dust, sparks)
    void renderTransparentPass(const std::vector<Robot>& robots,
                               double timeSeconds,
                               bool emergencyMode) const;

    // Math utility for computing planar shadow matrix
    static void buildShadowMatrix(const float lightPos[4], float floorY, float outMatrix[16]);

private:
    void initProceduralTextures();
    void initDustMotes();
    void renderGlowBillboards(const std::vector<Robot>& robots,
                             const Vec3& camRight,
                             const Vec3& camUp,
                             double timeSeconds,
                             bool emergencyMode) const;
    void renderLightCones(const std::vector<Robot>& robots, bool emergencyMode) const;
    void renderDustParticles() const;
    void renderDynamicSparks() const;

    bool shadowsEnabled_ = true;
    bool fogEnabled_ = true;
    bool heatmapEnabled_ = false;

    unsigned int glowTextureId_ = 0;

    std::vector<DustMote> dustMotes_;
    std::vector<DynamicSpark> sparks_;
    float brokenSparkTimer_ = 0.0f;
};
