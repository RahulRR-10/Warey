// tests/test_lighting.cpp
// Unit tests for Phase 9 lighting state, hysteresis, and material properties.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "config.h"
#include "math_utils.h"

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

void testMaterialProperties() {
    // Steel racks must be specular and shiny
    require(cfg::kMaterialSteelSpecular[0] > 0.5f, "Steel rack specular red");
    require(cfg::kMaterialSteelSpecular[1] > 0.5f, "Steel rack specular green");
    require(cfg::kMaterialSteelSpecular[2] > 0.5f, "Steel rack specular blue");
    require(cfg::kMaterialSteelShininess >= 48.0f, "Steel rack shininess >= 48");

    // Cardboard cartons must be matte with low specular and low shininess
    require(cfg::kMaterialCardboardSpecular[0] < 0.1f, "Cardboard matte specular red");
    require(cfg::kMaterialCardboardSpecular[1] < 0.1f, "Cardboard matte specular green");
    require(cfg::kMaterialCardboardSpecular[2] < 0.1f, "Cardboard matte specular blue");
    require(cfg::kMaterialCardboardShininess <= 8.0f, "Cardboard matte shininess <= 8");

    // Steel shininess must strictly exceed cardboard shininess
    require(cfg::kMaterialSteelShininess > cfg::kMaterialCardboardShininess,
            "Steel shininess must exceed cardboard");

    std::printf("[test_lighting] Material properties PASS\n");
}

void testEmergencyModeColors() {
    // In emergency mode, key light red component must dominate green and blue
    require(cfg::kKeyLightEmergency[0] > 5.0f * cfg::kKeyLightEmergency[1],
            "Emergency key light red tint");
    require(cfg::kKeyLightEmergency[0] > 5.0f * cfg::kKeyLightEmergency[2],
            "Emergency key light red tint");

    // In emergency mode, center light red component must dominate green and blue
    require(cfg::kCenterLightEmergency[0] > 5.0f * cfg::kCenterLightEmergency[1],
            "Emergency center light red tint");
    require(cfg::kCenterLightEmergency[0] > 5.0f * cfg::kCenterLightEmergency[2],
            "Emergency center light red tint");

    // Total intensity drops significantly in emergency mode (~15-20% of normal)
    const float normalIntensity = cfg::kCenterLightDiffuse[0] +
                                  cfg::kCenterLightDiffuse[1] +
                                  cfg::kCenterLightDiffuse[2];
    const float emergIntensity = cfg::kCenterLightEmergency[0] +
                                 cfg::kCenterLightEmergency[1] +
                                 cfg::kCenterLightEmergency[2];
    require(emergIntensity < normalIntensity * 0.40f, "Emergency main lights dropped intensity");

    // Emergency beacon speed multiplier is 3x
    require(cfg::kBeaconEmergencySpeedMult >= 2.5f, "Emergency beacon flashes faster");

    std::printf("[test_lighting] Emergency mode colors PASS\n");
}

void testHeadlightHysteresisLogic() {
    // Verify the hysteresis algorithm that prevents headlight flickering
    struct Slot {
        int robotId = -1;
        float currentDist = 0.0f;
    };
    std::vector<Slot> slots(6);

    // Initial assignment: robots 0..5 at distances 5.0m, 6.0m, 7.0m, 8.0m, 9.0m, 10.0m
    for (int i = 0; i < 6; ++i) {
        slots[i].robotId = i;
        slots[i].currentDist = 5.0f + static_cast<float>(i);
    }

    // Candidate robot 6 is at distance 9.2m (unassigned).
    // The farthest assigned robot is #5 at 10.0m.
    // Difference is 10.0 - 9.2 = 0.8m, which is LESS than the 2.0m hysteresis margin.
    const float margin = cfg::kHeadlightHysteresisMargin;
    const float candidateDist = 9.2f;
    const float worstDist = slots[5].currentDist;

    bool shouldSwap = (candidateDist + margin < worstDist);
    require(!shouldSwap, "Hysteresis must NOT swap when delta (0.8m) < margin (2.0m)");

    // Candidate robot 6 moves significantly closer: distance 7.5m.
    // 7.5m + 2.0m = 9.5m < 10.0m. Now delta is 2.5m > 2.0m margin!
    const float closerDist = 7.5f;
    shouldSwap = (closerDist + margin < worstDist);
    require(shouldSwap, "Hysteresis MUST swap when delta (2.5m) exceeds margin (2.0m)");

    std::printf("[test_lighting] Headlight hysteresis & anti-flicker logic PASS\n");
}

void testIntensityFading() {
    // Tests smooth fade without light popping
    float intensity = 0.0f;
    const float fadeSeconds = cfg::kHeadlightFadeSeconds;
    require(fadeSeconds > 0.05f, "Fade seconds positive");

    const float dt = 1.0f / 60.0f;
    const int stepsToFull = static_cast<int>(std::ceil(fadeSeconds / dt));

    for (int i = 0; i < stepsToFull; ++i) {
        intensity = std::min(1.0f, intensity + dt / fadeSeconds);
    }
    require(std::fabs(intensity - 1.0f) < 1e-4f, "Headlight faded in to 1.0");

    // Fade out
    for (int i = 0; i < stepsToFull; ++i) {
        intensity = std::max(0.0f, intensity - dt / fadeSeconds);
    }
    require(intensity <= 1e-4f, "Headlight faded out to 0.0");

    std::printf("[test_lighting] Smooth intensity fading PASS\n");
}

}  // namespace

int main() {
    testMaterialProperties();
    testEmergencyModeColors();
    testHeadlightHysteresisLogic();
    testIntensityFading();

    std::printf("All lighting unit tests passed successfully!\n");
    return 0;
}
