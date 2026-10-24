// app.h
// Top-level application state and orchestration.
//
// main.cpp owns the GLUT window and callbacks; this class owns the clock,
// simulation state and rendering. Later phases add the world simulation and
// multiple cameras behind this same interface.
#pragma once

#include "config.h"
#include "sim/fixed_timestep.h"

struct SimState {
    double timeSeconds = 0.0;
    float cubeAngleDeg = 0.0f;
};

class App {
public:
    App();

    // Called once after the GL context exists and before the main loop.
    void onInit();

    // GLUT callbacks (forwarded from main.cpp).
    void onReshape(int width, int height);
    void onDisplay();
    void onIdle();
    void onKeyboard(unsigned char key);

    // Stops the main loop. Safe to call more than once.
    void requestExit();

    // Prints wall-clock vs simulated time, used by the smoke test to prove
    // the fixed-step loop tracks real time.
    void logSummary() const;

    // Automated smoke testing: leave the main loop after this many rendered
    // frames. Zero (the default) means run until the user quits.
    void setFrameLimit(int frames);

    bool exitRequested() const { return exitRequested_; }

private:
    void setupGL();
    void applyProjection();
    void updateSimulation(double dt);
    void updateWindowTitle();

    static double nowSeconds();

    FixedTimestep stepClock_;
    SimState sim_;

    int viewportWidth_ = cfg::kWindowWidth;
    int viewportHeight_ = cfg::kWindowHeight;

    double lastFrameTime_ = 0.0;
    double fpsWindowStart_ = 0.0;
    double startTime_ = 0.0;
    int fpsFrames_ = 0;
    double fps_ = 0.0;
    int framesRendered_ = 0;
    int frameLimit_ = 0;

    bool firstIdle_ = true;
    bool firstDisplay_ = true;
    bool exitRequested_ = false;
};
