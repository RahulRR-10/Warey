// app.h
// Top-level application state and orchestration.
//
// main.cpp owns the GLUT window and callbacks; this class owns the clock,
// simulation state and rendering.
#pragma once

#include <cstdint>
#include <vector>

#include "audio.h"
#include "config.h"
#include "input.h"
#include "picking.h"
#include "render/camera.h"
#include "render/effects.h"
#include "render/environment.h"
#include "render/hud.h"
#include "render/lighting.h"
#include "render/textures.h"
#include "render/truck_shader.h"
#include "sim/fixed_timestep.h"
#include "sim/grid.h"
#include "sim/pathfinding.h"
#include "sim/reservation.h"
#include "sim/robot.h"
#include "sim/stats.h"
#include "sim/tasks.h"
#include "sim/traffic.h"

struct BayDrop {
    Int2 cell{};
    std::uint8_t variant = 0;
};

struct ConveyorBox {
    int id = 0;
    std::uint8_t variant = 0;
    float posX = 0.0f;
    float posY = 0.0f;
    float posZ = 0.0f;
    float speed = 1.35f;
    bool loaded = false;
};

enum class TruckState : std::uint8_t {
    Docked,
    Departing,
    Away,
    Approaching,
};

struct DeliveryTruck {
    TruckState state = TruckState::Docked;
    float posX = 37.40f;
    float posY = 0.0f;
    float posZ = 8.25f;
    float doorAngle = 1.0f;
    float stateTimer = 0.0f;
    int truckNumber = 101;
    int bayIndex = 0;
    float cabColor[3] = {0.08f, 0.38f, 0.88f};
    std::vector<std::uint8_t> cargoVariants;
};

struct SimState {
    double timeSeconds = 0.0;
    std::vector<Robot> robots;
    std::vector<BayDrop> bayDrops;
    std::vector<ConveyorBox> conveyorBoxes;
    std::vector<DeliveryTruck> trucks;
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
    void onMenu(int menuOption);

    // Stops the main loop. Safe to call more than once.
    void requestExit();

    // Prints wall-clock vs simulated time, used by the smoke test to prove
    // the fixed-step loop tracks real time.
    void logSummary() const;

    // Automated smoke testing: leave the main loop after this many rendered
    // frames. Zero (the default) means run until the user quits.
    void setFrameLimit(int frames);

    // Explicitly set fleet size (1..20)
    void setInitialRobotCount(int count) { userRobotCount_ = count; }

    // Phase 8 stress mode: 12 robots, an order every 0.5 s, and a bounded run
    // (default 300 s) for automated overlap/deadlock verification.
    void setStressMode(bool enabled, int seconds = cfg::kStressDurationSeconds);

    bool exitRequested() const { return exitRequested_; }

private:
    void setupGL();
    void initializeRobots();
    void enqueueManualOrder();
    void enqueueRushOrder();
    void enqueueInboundRestock();
    void enqueueBatchOrder();
    void handleRobotEvent(const RobotEvent& event);
    void updateSimulation(double dt);
    void togglePathOverlay();
    void renderPathOverlay() const;
    void drawPath(const std::vector<Int2>& cells,
                  const std::vector<Int2>& turnPoints,
                  bool isRush = false) const;
    void renderDroppedBoxes() const;
    void renderConveyorBoxes() const;
    void renderDeliveryTruck(const DeliveryTruck& truck) const;
    void renderDeliveryTrucks() const;
    void updateConveyorAndTruck(double dt);
    void dispatchDeliveryTruck(int specificTruck = -1);
    void runPathfindingSelfTest() const;
    void updateWindowTitle();
    void renderDebugOverlay() const;
    void setCameraMode(CameraMode mode);
    void assertNoOverlaps() const;
    void setupMenus();
    void handleMouseClick(int x, int y);
    void toggleSelectedRobotBroken();
    void sendSelectedRobotToCharger();
    void addRobot();
    void removeRobot();
    void decreaseSimSpeed();
    void increaseSimSpeed();
    void toggleSimPause();
    void updateFleetBatteryAndCharging(double dt);
    void toggleFog();
    void toggleShadows();
    void toggleHeatmap();
    void logEvent(EventSeverity severity, const char* text);

    static double nowSeconds();

    FixedTimestep stepClock_;
    SimState sim_;
    InputState input_;
    CameraController camera_;
    LightManager lighting_;
    Hud hud_;
    EffectsManager effects_;
    AudioManager audio_;
    Picker picker_;
    PickResult hoveredSlot_{};
    TextureManager textures_;
    Grid grid_;
    Environment environment_;
    TruckShader truckShader_;
    PathResult demoPath_;
    TaskQueue taskQueue_;
    Stats stats_;
    ReservationManager reservations_;
    TrafficManager traffic_;
    int robotCount_ = cfg::kRobotCount;
    int userRobotCount_ = 0;
    int nextRobotId_ = 5;
    float simSpeed_ = 1.0f;
    bool simPaused_ = false;
    bool stressMode_ = false;
    int stressDurationSeconds_ = cfg::kStressDurationSeconds;
    bool stressSummaryLogged_ = false;
    bool debugOverlay_ = false;
    bool pathOverlay_ = false;

    bool leftMouseDown_ = false;
    int leftClickStartX_ = 0;
    int leftClickStartY_ = 0;
    bool isLeftDragging_ = false;
    double lastHoverPickTime_ = 0.0;
    int lastHoverX_ = -1;
    int lastHoverY_ = -1;

    int viewportWidth_ = cfg::kWindowWidth;
    int viewportHeight_ = cfg::kWindowHeight;

    double lastFrameTime_ = 0.0;
    double lastFrameDelta_ = 0.016;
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
