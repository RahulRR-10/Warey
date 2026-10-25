// tests/test_effects.cpp
// Unit tests for Phase 14 Visual Effects (Planar shadow matrix math, particles, toggles).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "config.h"
#include "math_utils.h"
#include "render/effects.h"

#define TEST_ASSERT(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "Assertion failed: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
        std::exit(1); \
    } \
} while (0)

void multiplyPoint(const float mat[16], float x, float y, float z, float& ox, float& oy, float& oz, float& ow) {
    ox = mat[0] * x + mat[4] * y + mat[8] * z + mat[12];
    oy = mat[1] * x + mat[5] * y + mat[9] * z + mat[13];
    oz = mat[2] * x + mat[6] * y + mat[10] * z + mat[14];
    ow = mat[3] * x + mat[7] * y + mat[11] * z + mat[15];
}

void testPlanarShadowMatrixDirectional() {
    // Directional light: w = 0
    const float light[4] = {0.45f, 1.0f, 0.65f, 0.0f};
    const float floorY = cfg::kShadowFloorY;

    float mat[16];
    EffectsManager::buildShadowMatrix(light, floorY, mat);

    // Test multiple points at different heights
    const float testPoints[3][3] = {
        {10.0f, 2.5f, 8.0f},
        {4.0f, 0.5f, 14.0f},
        {22.0f, 4.0f, 6.0f}
    };

    for (int i = 0; i < 3; ++i) {
        const float x = testPoints[i][0];
        const float y = testPoints[i][1];
        const float z = testPoints[i][2];

        float ox, oy, oz, ow;
        multiplyPoint(mat, x, y, z, ox, oy, oz, ow);

        TEST_ASSERT(std::abs(ow) > 1e-5f);
        const float projX = ox / ow;
        const float projY = oy / ow;
        const float projZ = oz / ow;

        // Y must project exactly onto the floor plane
        TEST_ASSERT(std::abs(projY - floorY) < 1e-4f);

        // Expected X and Z for directional projection:
        const float expectedX = x - (light[0] / light[1]) * (y - floorY);
        const float expectedZ = z - (light[2] / light[1]) * (y - floorY);

        TEST_ASSERT(std::abs(projX - expectedX) < 1e-4f);
        TEST_ASSERT(std::abs(projZ - expectedZ) < 1e-4f);
    }

    std::printf("[test] Directional planar shadow projection math: PASS\n");
}

void testPlanarShadowMatrixPositional() {
    // Point light: w = 1
    const float light[4] = {16.0f, 18.0f, 9.0f, 1.0f};
    const float floorY = cfg::kShadowFloorY;

    float mat[16];
    EffectsManager::buildShadowMatrix(light, floorY, mat);

    const float testX = 12.0f;
    const float testY = 3.0f;
    const float testZ = 7.0f;

    float ox, oy, oz, ow;
    multiplyPoint(mat, testX, testY, testZ, ox, oy, oz, ow);

    TEST_ASSERT(std::abs(ow) > 1e-5f);
    const float projX = ox / ow;
    const float projY = oy / ow;
    const float projZ = oz / ow;

    // Projected Y must be exactly on the floor plane
    TEST_ASSERT(std::abs(projY - floorY) < 1e-4f);

    // Projected point must be collinear with light source and original point:
    // P_proj = Light + t * (Point - Light)
    // t = (floorY - Light.y) / (Point.y - Light.y)
    const float t = (floorY - light[1]) / (testY - light[1]);
    const float expectedX = light[0] + t * (testX - light[0]);
    const float expectedZ = light[2] + t * (testZ - light[2]);

    TEST_ASSERT(std::abs(projX - expectedX) < 1e-4f);
    TEST_ASSERT(std::abs(projZ - expectedZ) < 1e-4f);

    std::printf("[test] Positional point-light planar shadow math: PASS\n");
}

void testDynamicSparksIntegration() {
    EffectsManager effects;

    // Trigger pick sparks
    effects.triggerPickSparks({10.0f, 1.5f, 8.0f});

    std::vector<Robot> robots;
    // Advance simulation by 0.1s
    effects.update(0.1f, robots);

    // Advance simulation until all sparks expire (e.g. 2.0s)
    effects.update(2.0f, robots);

    // Toggles check
    TEST_ASSERT(effects.shadowsEnabled());
    effects.toggleShadows();
    TEST_ASSERT(!effects.shadowsEnabled());

    TEST_ASSERT(effects.fogEnabled());
    effects.toggleFog();
    TEST_ASSERT(!effects.fogEnabled());

    TEST_ASSERT(!effects.heatmapEnabled());
    effects.toggleHeatmap();
    TEST_ASSERT(effects.heatmapEnabled());

    std::printf("[test] Dynamic sparks physics update & effect toggles: PASS\n");
}

int main() {
    std::printf("=== test_effects (Phase 14) ===\n");
    testPlanarShadowMatrixDirectional();
    testPlanarShadowMatrixPositional();
    testDynamicSparksIntegration();
    std::printf("All Phase 14 Visual Effects tests PASSED.\n");
    return 0;
}
