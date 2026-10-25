// tests/test_camera.cpp
// Unit tests for Phase 10 camera maths, Catmull-Rom splines, and smooth transitions.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "config.h"
#include "math_utils.h"

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

void testMathInterpolations() {
    // 1. lerp and lerpf
    require(std::fabs(lerpf(10.0f, 20.0f, 0.0f) - 10.0f) < 1e-6f, "lerpf at t=0");
    require(std::fabs(lerpf(10.0f, 20.0f, 0.5f) - 15.0f) < 1e-6f, "lerpf at t=0.5");
    require(std::fabs(lerpf(10.0f, 20.0f, 1.0f) - 20.0f) < 1e-6f, "lerpf at t=1.0");

    const Vec3 vA{0.0f, 10.0f, -5.0f};
    const Vec3 vB{10.0f, 20.0f, 5.0f};
    const Vec3 vMid = lerp(vA, vB, 0.5f);
    require(std::fabs(vMid.x - 5.0f) < 1e-6f, "lerp Vec3.x");
    require(std::fabs(vMid.y - 15.0f) < 1e-6f, "lerp Vec3.y");
    require(std::fabs(vMid.z - 0.0f) < 1e-6f, "lerp Vec3.z");

    // 2. smoothStep
    require(std::fabs(smoothStep(0.0f) - 0.0f) < 1e-6f, "smoothStep at 0");
    require(std::fabs(smoothStep(1.0f) - 1.0f) < 1e-6f, "smoothStep at 1");
    require(std::fabs(smoothStep(0.5f) - 0.5f) < 1e-6f, "smoothStep at 0.5");
    require(std::fabs(smoothStep(-0.5f) - 0.0f) < 1e-6f, "smoothStep clamp low");
    require(std::fabs(smoothStep(1.5f) - 1.0f) < 1e-6f, "smoothStep clamp high");

    // Smoothstep ease-in and ease-out: at t=0.1, s < 0.1; at t=0.9, s > 0.9
    require(smoothStep(0.1f) < 0.1f, "smoothStep ease in");
    require(smoothStep(0.9f) > 0.9f, "smoothStep ease out");

    std::printf("[test_camera] math interpolation PASS\n");
}

void testCatmullRomSpline() {
    // Exact endpoints: Catmull-Rom through p1 and p2 must equal p1 at t=0 and p2 at t=1
    const Vec3 p0{0.0f, 0.0f, 0.0f};
    const Vec3 p1{2.0f, 4.0f, 6.0f};
    const Vec3 p2{6.0f, 8.0f, 10.0f};
    const Vec3 p3{8.0f, 10.0f, 12.0f};

    const Vec3 at0 = catmullRom(p0, p1, p2, p3, 0.0f);
    require(length(at0 - p1) < 1e-5f, "Catmull-Rom at t=0 must match p1");

    const Vec3 at1 = catmullRom(p0, p1, p2, p3, 1.0f);
    require(length(at1 - p2) < 1e-5f, "Catmull-Rom at t=1 must match p2");

    // Collinear points: midpoint must match arithmetic average
    const Vec3 c0{0.0f, 0.0f, 0.0f};
    const Vec3 c1{1.0f, 1.0f, 1.0f};
    const Vec3 c2{2.0f, 2.0f, 2.0f};
    const Vec3 c3{3.0f, 3.0f, 3.0f};
    const Vec3 mid = catmullRom(c0, c1, c2, c3, 0.5f);
    require(length(mid - Vec3{1.5f, 1.5f, 1.5f}) < 1e-5f, "Catmull-Rom collinear midpoint");

    std::printf("[test_camera] Catmull-Rom spline formulation PASS\n");
}

void testFlythroughWaypoints() {
    // Verify preset waypoints loop smoothly and stay within warehouse boundaries
    const int N = cfg::kFlythroughWaypointCount;
    require(N >= 4, "Flythrough needs at least 4 waypoints for Catmull-Rom");

    auto makeVec = [](int idx, int offset) -> Vec3 {
        return Vec3{
            cfg::kFlythroughWaypoints[idx][offset + 0],
            cfg::kFlythroughWaypoints[idx][offset + 1],
            cfg::kFlythroughWaypoints[idx][offset + 2],
        };
    };

    // Test 100 samples along the entire closed loop
    Vec3 prevEye{};
    bool first = true;
    for (int sample = 0; sample <= 100; ++sample) {
        const float u = static_cast<float>(sample) * (static_cast<float>(N) / 100.0f);
        const int i1 = static_cast<int>(u) % N;
        const float t = u - static_cast<float>(static_cast<int>(u));

        const int i0 = (i1 + N - 1) % N;
        const int i2 = (i1 + 1) % N;
        const int i3 = (i1 + 2) % N;

        const Vec3 eye = catmullRom(makeVec(i0, 0), makeVec(i1, 0), makeVec(i2, 0), makeVec(i3, 0), t);
        const Vec3 tgt = catmullRom(makeVec(i0, 3), makeVec(i1, 3), makeVec(i2, 3), makeVec(i3, 3), t);

        // Bounds checks: eye must remain inside warehouse walls and below ceiling
        require(eye.x > 0.0f && eye.x < cfg::kWarehouseWidth, "Flythrough eye X inside warehouse");
        require(eye.y > 0.3f && eye.y < cfg::kCeilingHeight, "Flythrough eye Y above floor and below ceiling");
        require(eye.z > 0.0f && eye.z < cfg::kWarehouseDepth, "Flythrough eye Z inside warehouse");

        // Target must not collapse to eye
        require(length(tgt - eye) > 1.0f, "Flythrough target separated from eye");

        if (!first) {
            // Continuity: delta between consecutive 1% samples must be small and bounded
            require(length(eye - prevEye) < 2.5f, "Flythrough spline continuity");
        }
        prevEye = eye;
        first = false;
    }

    std::printf("[test_camera] Flythrough waypoints & bounds PASS\n");
}

void testTransitionBlending() {
    const Vec3 startEye{34.0f, 20.0f, 34.0f};
    const Vec3 startTarget{18.0f, 1.4f, 9.0f};
    const Vec3 goalEye{4.0f, 1.5f, 4.0f};
    const Vec3 goalTarget{4.0f, 1.5f, 9.0f};

    const float duration = 0.8f;
    const int steps = 40;
    Vec3 prevEye = startEye;

    for (int i = 0; i <= steps; ++i) {
        const float time = static_cast<float>(i) * (duration / static_cast<float>(steps));
        const float s = smoothStep(time / duration);
        const Vec3 currentEye = lerp(startEye, goalEye, s);
        const Vec3 currentTarget = lerp(startTarget, goalTarget, s);

        if (i == 0) {
            require(length(currentEye - startEye) < 1e-5f, "Transition at t=0 matches start");
            require(length(currentTarget - startTarget) < 1e-5f, "Transition target at t=0 matches start");
        }
        if (i == steps) {
            require(length(currentEye - goalEye) < 1e-5f, "Transition at t=duration matches goal");
            require(length(currentTarget - goalTarget) < 1e-5f, "Transition target at t=duration matches goal");
        }

        // Monotonic progression toward goal
        require(length(currentEye - goalEye) <= length(prevEye - goalEye) + 1e-5f, "Transition eye monotonic");
        prevEye = currentEye;
    }

    std::printf("[test_camera] Smooth transitions (0.8s blend) PASS\n");
}

}  // namespace

int main() {
    testMathInterpolations();
    testCatmullRomSpline();
    testFlythroughWaypoints();
    testTransitionBlending();

    std::printf("All camera & transition unit tests passed successfully!\n");
    return 0;
}
