// app.h
// Top-level application state and orchestration.
//
// main.cpp owns the GLUT window and callbacks; this class owns the clock,
// simulation state and rendering. Later phases add the world simulation and
// multiple cameras behind this same interface.
#pragma once

#include <cstdint>
#include <random>
#include <vector>

#include "config.h"
#include "input.h"
#include "render/camera.h"
#include "render/environment.h"
#include "render/textures.h"
#include "sim/fixed_timestep.h"
#include "sim/grid.h"
#include "sim/pathfinding.h"
#include "sim/robot.h"

struct BayDrop {
    Int2 cell{};
    std::uint8_t variant = 0;
};

struct SimState {
    double timeSeconds = 0.0;
    Robot robot;  // Phase 6 single-robot scene; Phase 7 replaces this with a fleet.
    std::vector<BayDrop> bayDrops;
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
    void onKeyboardUp(unsigned char key);
    void onSpecialKeyDown(int key);
    void onSpecialKeyUp(int key);
    void onMouse(int button, int state, int x, int y);
    void onMouseMotion(int x, int y);
    void onMousePassiveMotion(int x, int y);
    void onMouseWheel(int direction);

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
    void initializeRobot();
    void dispatchRandomTask();
    void handleRobotEvent(const RobotEvent& event);
    void updateSimulation(double dt);
    void togglePathOverlay();
    void renderPathOverlay() const;
    void drawPath(const std::vector<Int2>& cells,
                  const std::vector<Int2>& turnPoints) const;
    void renderDroppedBoxes() const;
    void runPathfindingSelfTest() const;
    void updateWindowTitle();
    void renderDebugOverlay() const;
    void setCameraMode(CameraMode mode);

    static double nowSeconds();

    FixedTimestep stepClock_;
    SimState sim_;
    InputState input_;
    CameraController camera_;
    TextureManager textures_;
    Grid grid_;
    Environment environment_;
    PathResult demoPath_;
    std::mt19937 rng_;
    int nextTaskId_ = 1;
    bool debugOverlay_ = false;
    bool pathOverlay_ = false;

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
