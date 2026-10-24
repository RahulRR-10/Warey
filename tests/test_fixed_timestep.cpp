// tests/test_fixed_timestep.cpp
// Verifies the Phase 0 acceptance criterion "simulation speed does not depend
// on frame rate" without opening a window.
#include <cstdio>
#include <cstdlib>
#include <cmath>

#include "sim/fixed_timestep.h"

namespace {

constexpr double kStep = 1.0 / 60.0;
constexpr double kMaxFrameDelta = 0.1;
constexpr int kMaxStepsPerFrame = 8;

void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

long long simulate(double fps, double seconds) {
    FixedTimestep clock(kStep, kMaxFrameDelta, kMaxStepsPerFrame);
    const int frames = static_cast<int>(std::llround(fps * seconds));
    long long ticks = 0;
    for (int i = 0; i < frames; ++i) {
        ticks += clock.advance(1.0 / fps);
    }
    return ticks;
}

}  // namespace

int main() {
    // Ten simulated seconds at three common frame rates should each produce
    // 600 ticks (±1 because the final partial tick may not be due yet).
    const long long at30 = simulate(30.0, 10.0);
    const long long at60 = simulate(60.0, 10.0);
    const long long at144 = simulate(144.0, 10.0);

    std::printf("10 s of simulation -> ticks at 30/60/144 FPS: %lld / %lld / %lld (expected ~600)\n",
                at30, at60, at144);

    require(std::llabs(at30 - 600) <= 1, "30 FPS run is not 10 simulated seconds");
    require(std::llabs(at60 - 600) <= 1, "60 FPS run is not 10 simulated seconds");
    require(std::llabs(at144 - 600) <= 1, "144 FPS run is not 10 simulated seconds");
    require(std::llabs(at30 - at144) <= 1, "30 FPS and 144 FPS runs diverged");

    // A long stall (debugger, window drag) must be clamped to 100 ms, i.e. at
    // most six 1/60 s ticks, not fast-forward five real seconds.
    FixedTimestep stall(kStep, kMaxFrameDelta, kMaxStepsPerFrame);
    const int stallTicks = stall.advance(5.0);
    require(stallTicks >= 5 && stallTicks <= 6, "frame delta was not clamped to 0.1 s");

    // Garbage deltas are ignored.
    FixedTimestep invalid(kStep, kMaxFrameDelta, kMaxStepsPerFrame);
    require(invalid.advance(-1.0) == 0, "negative frame delta produced ticks");
    require(invalid.advance(0.0) == 0, "zero frame delta produced ticks");

    // The spiral-of-death guard must cap work per frame.
    FixedTimestep capped(kStep, 1.0, 3);
    require(capped.advance(1.0) == 3, "max steps per frame was not enforced");

    std::printf("Fixed timestep tests passed.\n");
    return 0;
}
