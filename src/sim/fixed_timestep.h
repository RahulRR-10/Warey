// sim/fixed_timestep.h
// Turns a variable-length real frame delta into a whole number of fixed
// simulation ticks.
//
// Why a fixed timestep?
//   A physics/simulation update that receives the raw frame delta changes
//   behaviour when FPS changes. By always stepping the simulation by exactly
//   kSimDt, a run at 30 FPS produces the same result as a run at 144 FPS
//   (only the number of ticks per rendered frame differs). The leftover
//   fraction is kept in the accumulator for the next frame.
//
// This class contains no OpenGL calls, so it can be unit-tested without
// creating a window (see tests/test_fixed_timestep.cpp).
#pragma once

#include <cassert>
#include <cmath>

class FixedTimestep {
public:
    FixedTimestep(double stepSeconds, double maxFrameDelta, int maxStepsPerFrame)
        : step_(stepSeconds),
          maxFrameDelta_(maxFrameDelta),
          maxStepsPerFrame_(maxStepsPerFrame) {
        assert(step_ > 0.0);
        assert(maxFrameDelta_ > 0.0);
        assert(maxStepsPerFrame_ > 0);
    }

    // Adds one real frame delta and returns how many full sim ticks are due.
    // Negative and NaN deltas are ignored. Very large deltas are clamped so a
    // debugger pause or window drag cannot fast-forward the simulation.
    int advance(double frameDelta) {
        if (!(frameDelta > 0.0)) {
            return 0;
        }
        if (frameDelta > maxFrameDelta_) {
            frameDelta = maxFrameDelta_;
        }

        accumulator_ += frameDelta;

        int steps = 0;
        while (accumulator_ >= step_ && steps < maxStepsPerFrame_) {
            accumulator_ -= step_;
            ++steps;
            ++ticks_;
        }

        // If even the per-frame cap cannot drain the accumulator we are
        // running below the simulation rate. Drop the backlog rather than
        // spiralling forever (the next frame would be even more behind).
        if (steps == maxStepsPerFrame_ && accumulator_ >= step_) {
            accumulator_ = std::fmod(accumulator_, step_);
        }

        return steps;
    }

    // Fraction of a tick left over, in [0, 1). Render code can use this to
    // interpolate between the previous and current simulation states.
    double alpha() const { return accumulator_ / step_; }

    // Number of sim ticks since construction (useful for logging/tests).
    unsigned long long ticks() const { return ticks_; }

    void reset() {
        accumulator_ = 0.0;
        ticks_ = 0;
    }

private:
    double step_;
    double maxFrameDelta_;
    int maxStepsPerFrame_;
    double accumulator_ = 0.0;
    unsigned long long ticks_ = 0;
};
