// app.cpp
// Application loop plus the Phase 3 warehouse, Phase 5 path overlay, Phase 6
// robot task and Phase 7 four-robot order queue/dispatcher.
#include "app.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>

#include "render/draw_utils.h"
#include "render/robot_model.h"
#include "sim/traffic.h"

#ifdef _WIN32
#include <windows.h>
#endif

// Windows' <GL/gl.h> only declares OpenGL 1.1 constants. These are core
// OpenGL 1.2/1.3, so define them locally instead of adding GLEW just for
// constants.
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif
#ifndef GL_SAMPLES
#define GL_SAMPLES 0x80A9
#endif
#ifndef GL_SAMPLE_BUFFERS
#define GL_SAMPLE_BUFFERS 0x80A8
#endif
#ifndef GL_LIGHT_MODEL_COLOR_CONTROL
#define GL_LIGHT_MODEL_COLOR_CONTROL 0x81F8
#endif
#ifndef GL_SEPARATE_SPECULAR_COLOR
#define GL_SEPARATE_SPECULAR_COLOR 0x81FA
#endif

namespace {

// Loaded robots get first use of the traffic reservations each tick, then
// robots heading to the bay, then empty robots and parking returns. This keeps
// a robot that is already carrying a parcel from being stuck behind an empty
// robot that has no immediate work.
int trafficPriority(const Robot& robot) {
    if (robot.carrying) {
        return 3;
    }
    if (robot.state == RobotState::ToBay || robot.state == RobotState::Drop) {
        return 2;
    }
    if (robot.state == RobotState::ToParking) {
        return 0;
    }
    return 1;
}

// Optional VSync through WGL. GLUT itself does not expose swap interval, so
// we ask the driver directly. This only affects the frame rate, never the
// simulation (that is what the fixed-timestep clock is for).
void enableVSync() {
#ifdef _WIN32
    using SwapIntervalProc = BOOL(WINAPI*)(int);
    auto swapInterval = reinterpret_cast<SwapIntervalProc>(
        wglGetProcAddress("wglSwapIntervalEXT"));
    if (swapInterval != nullptr && swapInterval(1) != FALSE) {
        std::printf("[init] VSync enabled\n");
    } else {
        std::printf("[init] VSync unavailable; frame rate is uncapped\n");
    }
#else
    std::printf("[init] VSync not managed on this platform\n");
#endif
}

App* s_currentApp = nullptr;

void menuCallback(int option) {
    if (s_currentApp != nullptr) {
        s_currentApp->onMenu(option);
    }
}

}  // namespace

App::App()
    : stepClock_(cfg::kSimDt, cfg::kMaxFrameDelta, cfg::kMaxSimStepsPerFrame) {}

double App::nowSeconds() {
    using Clock = std::chrono::steady_clock;
    static const Clock::time_point start = Clock::now();
    return std::chrono::duration<double>(Clock::now() - start).count();
}

void App::onInit() {
    viewportWidth_ = std::max(1, glutGet(GLUT_WINDOW_WIDTH));
    viewportHeight_ = std::max(1, glutGet(GLUT_WINDOW_HEIGHT));

    setupGL();
    enableVSync();
    camera_.apply(viewportWidth_, viewportHeight_);
    const std::size_t loadedTextures = textures_.loadAll(cfg::kTextureDir);

    grid_.generate();

#ifndef NDEBUG
    runPathfindingSelfTest();
#endif
    std::printf("[path] 4-connected A* ready (Manhattan heuristic); T toggles overlay\n");
    environment_.build(grid_, textures_);
    initializeRobots();

    taskQueue_.reset(cfg::kTaskRandomSeed, sim_.timeSeconds);
    taskQueue_.setAutoRate(stressMode_ ? cfg::kStressOrderRatePerSecond
                                       : cfg::kTaskAutoRatePerSecond);
    taskQueue_.setAutoEnabled(cfg::kTaskAutoStartEnabled);
    stats_.reset(sim_.timeSeconds);

    const int initialOrders =
        stressMode_ ? cfg::kStressRobotCount : cfg::kTaskInitialOrders;
    for (int i = 0; i < initialOrders; ++i) {
        taskQueue_.enqueueRandomPick(grid_, sim_.timeSeconds);
    }

    if (stressMode_) {
        std::printf("[stress] 12 robots, 2 orders/s, %.0f s run\n",
                    static_cast<double>(stressDurationSeconds_));
        std::fflush(stdout);
    }

    const GLubyte* version = glGetString(GL_VERSION);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    GLint stencilBits = 0;
    GLint sampleCount = 0;
    GLint sampleBuffers = 0;
    glGetIntegerv(GL_STENCIL_BITS, &stencilBits);
    glGetIntegerv(GL_SAMPLES, &sampleCount);
    glGetIntegerv(GL_SAMPLE_BUFFERS, &sampleBuffers);

    const GLubyte* vendor = glGetString(GL_VENDOR);
    std::printf("[init] Active GPU     : %s (%s)\n",
                renderer ? reinterpret_cast<const char*>(renderer) : "unknown",
                vendor ? reinterpret_cast<const char*>(vendor) : "unknown");
    std::printf("[init] OpenGL version : %s\n", version ? reinterpret_cast<const char*>(version) : "unknown");
    std::printf("[init] Stencil bits   : %d (Phase 14 needs >= 1)\n", stencilBits);
    std::printf("[init] Multisampling  : %d buffer(s), %d sample(s) (GLUT_MULTISAMPLE requested)\n",
                sampleBuffers, sampleCount);
    std::printf("[init] Fixed timestep : %.4f s (%.0f Hz), frame clamp %.2f s\n",
                cfg::kSimDt, 1.0 / cfg::kSimDt, cfg::kMaxFrameDelta);
    std::printf("[init] Camera         : %s (1 = overview, 4 = free-fly, D = grid, T = path)\n",
                camera_.modeName());
    std::printf("[init] Textures       : %zu/%zu loaded (%zu fallback)\n",
                loadedTextures, textureManifestSize(), textures_.failedCount());
    std::fflush(stdout);

    if (textures_.failedCount() > 0) {
        std::fprintf(stderr,
                     "[warn] %zu texture(s) failed to load; magenta checker fallback is active.\n",
                     textures_.failedCount());
    }

    if (stencilBits < 1) {
        std::fprintf(stderr, "[warn] No stencil buffer was allocated; planar shadows will not work.\n");
    }

    // Phase 11 & 12: Initialize audio soundscape and context menus
    audio_.init(cfg::kSoundDir);
    setupMenus();

    // Phase 14: Initialize visual effects (procedural glow textures, dust motes)
    effects_.initGL();

    logEvent(EventSeverity::Info, "DIGITAL TWIN supervisor initialized");
    logEvent(EventSeverity::Success, "Fleet online: 6 shuttle robots operational");

    glutSetWindowTitle(cfg::kWindowTitle);
}

void App::setupGL() {
    glClearColor(cfg::kClearColor[0], cfg::kClearColor[1],
                 cfg::kClearColor[2], cfg::kClearColor[3]);
    glClearDepth(1.0);
    glClearStencil(0);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_MULTISAMPLE);

    // Phase 9 lighting manager: key light, center light, headlights and materials
    lighting_.initGL();

    // Textures modulate the lit surface colour. TextureManager::bind() sets
    // this again per texture, but setting it once makes the default explicit.
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

void App::onReshape(int width, int height) {
    // A minimized window reports 0x0; keep a valid projection.
    viewportWidth_ = std::max(1, width);
    viewportHeight_ = std::max(1, height);
    camera_.apply(viewportWidth_, viewportHeight_);

    std::printf("[app] viewport %dx%d (aspect %.3f)\n",
                viewportWidth_, viewportHeight_,
                static_cast<double>(viewportWidth_) / viewportHeight_);
    std::fflush(stdout);
}

void App::onIdle() {
    const double now = nowSeconds();

    // Start timing on the first idle callback, not during onInit(): window
    // creation / first-present can stall for a few hundred ms and that is not
    // simulation time. This also keeps the smoke-test ratio honest.
    if (firstIdle_) {
        lastFrameTime_ = now;
        fpsWindowStart_ = now;
        startTime_ = now;
        firstIdle_ = false;
    }

    double frameDelta = now - lastFrameTime_;
    lastFrameTime_ = now;
    lastFrameDelta_ = frameDelta;

#ifdef _WIN32
    // Frame pacer: prevent uncapped busy-spinning that causes laptop overheating and stutter
    if (frameDelta < 0.005) {
        Sleep(1);
    }
#endif

    // FixedTimestep also rejects negative deltas and clamps stalls.
    if (!simPaused_) {
        const double scaledDelta = frameDelta * static_cast<double>(simSpeed_);
        const int steps = stepClock_.advance(scaledDelta);
        for (int i = 0; i < steps; ++i) {
            updateSimulation(cfg::kSimDt);
        }
    }

    // Camera movement is a view concern, not simulation state. It uses the
    // same clamped real delta so free-fly speed is frame-rate independent.
    const double cameraDt = std::max(0.0, std::min(frameDelta, cfg::kMaxFrameDelta));
    camera_.update(input_, cameraDt, sim_.robots);
    input_.endFrame();

    glutPostRedisplay();
}

void App::updateSimulation(double dt) {
    sim_.timeSeconds += dt;

    // Run the cooperative traffic manager before individual robot updates.
    // This detects deadlock cycles, issues proactive reroutes and marks
    // robots that should yield this tick.
    traffic_.update(grid_, sim_.robots, reservations_, static_cast<float>(dt));

    std::vector<std::size_t> updateOrder(sim_.robots.size());
    for (std::size_t i = 0; i < updateOrder.size(); ++i) {
        updateOrder[i] = i;
    }
    std::stable_sort(updateOrder.begin(), updateOrder.end(),
                     [&](std::size_t a, std::size_t b) {
                         const int pa = traffic_.priority(sim_.robots[a]);
                         const int pb = traffic_.priority(sim_.robots[b]);
                         if (pa != pb) {
                             return pa > pb;
                         }
                         return a < b;
                     });
    for (std::size_t index : updateOrder) {
        Robot& robot = sim_.robots[index];
        const float beaconMult = lighting_.emergencyMode() ? 3.0f : 1.0f;
        const RobotEvent event =
            updateRobot(robot, grid_, static_cast<float>(dt), &reservations_, beaconMult);
        handleRobotEvent(event);
    }

    // Generate and dispatch after robot updates so a robot that just returned
    // to IDLE can receive the next order on the same tick.
    taskQueue_.update(sim_.timeSeconds, dt, grid_, sim_.robots, &reservations_);
    stats_.update(sim_.timeSeconds, dt, sim_.robots);
    stats_.maybePrint(sim_.timeSeconds);

    // Phase 15: Fleet battery monitoring and low-battery charger dispatch
    updateFleetBatteryAndCharging(dt);

    // Phase 14: Update dust motes, dynamic sparks and broken robot effects
    effects_.update(static_cast<float>(dt), sim_.robots);

    if (taskQueue_.pendingCount() == 0) {
        for (Robot& robot : sim_.robots) {
            if (robot.state == RobotState::Idle && robot.taskId < 0 &&
                robot.cell != robot.homeCell) {
                parkRobot(robot, grid_, robot.homeCell, &reservations_);
            }
        }
    }
    assertNoOverlaps();

    if (stressMode_ && !stressSummaryLogged_ &&
        sim_.timeSeconds >= static_cast<double>(stressDurationSeconds_)) {
        stressSummaryLogged_ = true;
        std::printf("[stress] completed %.0f s: %d robots, done %d, active %d, "
                    "pending %d, failed %d, util %.0f%%\n",
                    sim_.timeSeconds, robotCount_, taskQueue_.doneCount(),
                    taskQueue_.activeCount(), taskQueue_.pendingCount(),
                    taskQueue_.failedCount(), stats_.utilization() * 100.0);
        std::printf("[stress] traffic: %d deadlocks resolved, %d proactive reroutes\n",
                    traffic_.deadlocksResolved(), traffic_.proactiveReroutes());
        for (const Robot& robot : sim_.robots) {
            const Int2 goal = robot.path.empty() ? robot.homeCell
                                                 : robot.path.back();
            std::printf("[stress] robot #%d state=%d cell=(%d,%d) next=(%d,%d) "
                        "goal=(%d,%d) wait=%.1f replans=%d carry=%d task=%d\n",
                        robot.id, static_cast<int>(robot.state), robot.cell.x,
                        robot.cell.z, robot.nextCell.x, robot.nextCell.z,
                        goal.x, goal.z, static_cast<double>(robot.waitTimer),
                        robot.replanCount, robot.carrying ? 1 : 0,
                        robot.taskId);
        }
        std::fflush(stdout);
        requestExit();
    }
}

void App::initializeRobots() {
    sim_.robots.clear();
    if (userRobotCount_ > 0) {
        robotCount_ = std::min(cfg::kMaxFleetRobots, std::max(1, userRobotCount_));
    } else {
        robotCount_ = stressMode_ ? cfg::kStressRobotCount : cfg::kRobotCount;
    }
    nextRobotId_ = robotCount_ + 1;

    for (int i = 0; i < robotCount_; ++i) {
        Robot robot;
        Int2 cell;
        Int2 home;
        if (i < cfg::kParkingCellCount) {
            cell = (stressMode_ || userRobotCount_ > 4)
                       ? Int2{cfg::kParkingCells[i][0], cfg::kParkingCells[i][1]}
                       : Int2{cfg::kRobotSpawnCells[i][0], cfg::kRobotSpawnCells[i][1]};
            home = Int2{cfg::kParkingCells[i][0], cfg::kParkingCells[i][1]};
        } else {
            // Extra robots beyond parking block spawn in upper aisle (row z=1)
            const int extraIdx = i - cfg::kParkingCellCount;
            cell = Int2{1 + extraIdx * 2, 1};
            home = cell;
        }
        initRobot(robot, i + 1, cell, grid_, 0.0f);
        robot.homeCell = home;
        sim_.robots.push_back(robot);
    }

    reservations_.reset(grid_);
    for (Robot& robot : sim_.robots) {
        reservations_.seed(robot.id, robot.cell);
    }
    traffic_.reset(grid_, robotCount_);

    std::printf("[fleet] %d robots ready; parking block at x=16..19, "
                "z=8..10; O toggles auto orders, SPACE queues a manual order\n",
                robotCount_);
    std::fflush(stdout);
}

void App::enqueueManualOrder() {
    const int taskId =
        taskQueue_.enqueueRandomPick(grid_, sim_.timeSeconds, true);
    if (taskId < 0) {
        std::printf("[orders] manual order rejected: no unreserved pickable slot\n");
        std::fflush(stdout);
        logEvent(EventSeverity::Warning, "Manual order rejected: no available slot");
    } else {
        char msg[96];
        std::snprintf(msg, sizeof(msg), "Order #%d dispatched for random rack slot", taskId);
        logEvent(EventSeverity::Info, msg);
    }
}

void App::handleRobotEvent(const RobotEvent& event) {
    Robot* robot = nullptr;
    for (Robot& candidate : sim_.robots) {
        if (candidate.id == event.robotId) {
            robot = &candidate;
            break;
        }
    }

    auto parkIfIdle = [&](Robot* candidate) {
        if (candidate == nullptr || candidate->state != RobotState::Idle ||
            candidate->cell == candidate->homeCell) {
            return;
        }
        // With orders waiting, the robot is immediately useful at the bay or
        // rack access. Parking is for genuinely idle robots, not a mandatory
        // deadhead after every delivery.
        if (taskQueue_.pendingCount() > 0) {
            return;
        }
        if (parkRobot(*candidate, grid_, candidate->homeCell, &reservations_)) {
            std::printf("[park] robot #%d -> parking (%d,%d)\n",
                        candidate->id, candidate->homeCell.x,
                        candidate->homeCell.z);
        } else {
            std::printf("[park] robot #%d could not reach parking (%d,%d)\n",
                        candidate->id, candidate->homeCell.x,
                        candidate->homeCell.z);
        }
        std::fflush(stdout);
    };

    switch (event.type) {
        case RobotEventType::None:
            break;

        case RobotEventType::Picked: {
            const Vec3 slotPos = grid_.slotCenter(event.rackCell.x, event.rackCell.z, event.rackLevel);
            audio_.playPick(slotPos);
            effects_.triggerPickSparks(slotPos);

            if (taskQueue_.findTask(event.taskId) != nullptr) {
                taskQueue_.onPicked(event.taskId, grid_, sim_.timeSeconds);
            } else {
                Slot& slot = grid_.slot(event.rackCell.x, event.rackCell.z,
                                        event.rackLevel);
                slot.occupied = false;
                slot.reserved = false;
            }
            std::printf("[task] #%d picked box variant %u at R(%d,%d,L%d) "
                        "by robot #%d; rack slot now empty\n",
                        event.taskId, static_cast<unsigned>(event.variant),
                        event.rackCell.x, event.rackCell.z, event.rackLevel,
                        event.robotId);
            std::fflush(stdout);

            char evBuf[96];
            std::snprintf(evBuf, sizeof(evBuf), "Robot #%d picked box at R(%d,%d,L%d)",
                          event.robotId, event.rackCell.x, event.rackCell.z, event.rackLevel);
            logEvent(EventSeverity::Warning, evBuf);
            break;
        }

        case RobotEventType::Dropped: {
            const Vec3 bayPos = grid_.cellCenter(event.bayCell.x, event.bayCell.z);
            audio_.playDrop(bayPos);
            effects_.triggerDropDust(bayPos);

            sim_.bayDrops.push_back(BayDrop{event.bayCell, event.variant});
            while (sim_.bayDrops.size() >
                   static_cast<std::size_t>(cfg::kBayDropVisualLimit)) {
                sim_.bayDrops.erase(sim_.bayDrops.begin());
            }

            const Task* task =
                taskQueue_.onCompleted(event.taskId, sim_.timeSeconds);
            if (task != nullptr) {
                stats_.recordCompletion(*task);
            }

            const double battery = robot != nullptr
                                       ? static_cast<double>(robot->battery) * 100.0
                                       : 0.0;
            std::printf("[task] #%d DONE: box variant %u dropped at bay (%d,%d) "
                        "by robot #%d; battery %.0f%%; done=%d\n",
                        event.taskId, static_cast<unsigned>(event.variant),
                        event.bayCell.x, event.bayCell.z, event.robotId, battery,
                        taskQueue_.doneCount());
            std::fflush(stdout);

            char evBuf[96];
            std::snprintf(evBuf, sizeof(evBuf), "Robot #%d delivered order #%d to Bay (%d,%d)",
                          event.robotId, event.taskId, event.bayCell.x, event.bayCell.z);
            logEvent(EventSeverity::Success, evBuf);

            if (robot != nullptr && robot->battery < cfg::kRobotLowBatteryThreshold) {
                const Int2 charger = findNearestFreeCharger(*robot, grid_, sim_.robots, &reservations_);
                if (charger.x >= 0) {
                    sendRobotToCharger(*robot, grid_, charger, &reservations_);
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Robot #%d LOW BATTERY (%.0f%%) -> heading to charger (%d,%d)",
                                  robot->id, robot->battery * 100.0f, charger.x, charger.z);
                    logEvent(EventSeverity::Warning, msg);
                }
            } else {
                parkIfIdle(robot);
            }
            break;
        }

        case RobotEventType::Failed: {
            taskQueue_.onFailed(event.taskId, grid_, sim_.timeSeconds);
            std::printf("[task] #%d FAILED for robot #%d at cell (%d,%d)\n",
                        event.taskId, event.robotId,
                        robot != nullptr ? robot->cell.x : -1,
                        robot != nullptr ? robot->cell.z : -1);
            std::fflush(stdout);

            char evBuf[96];
            std::snprintf(evBuf, sizeof(evBuf), "Task #%d failed for Robot #%d",
                          event.taskId, event.robotId);
            logEvent(EventSeverity::Alert, evBuf);

            if (robot != nullptr && robot->battery < cfg::kRobotLowBatteryThreshold) {
                const Int2 charger = findNearestFreeCharger(*robot, grid_, sim_.robots, &reservations_);
                if (charger.x >= 0) {
                    sendRobotToCharger(*robot, grid_, charger, &reservations_);
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Robot #%d LOW BATTERY (%.0f%%) -> heading to charger (%d,%d)",
                                  robot->id, robot->battery * 100.0f, charger.x, charger.z);
                    logEvent(EventSeverity::Warning, msg);
                }
            } else {
                parkIfIdle(robot);
            }
            break;
        }
    }
}

void App::renderDroppedBoxes() const {
    if (sim_.bayDrops.empty()) {
        return;
    }

    static const TextureId kVariants[3] = {
        TextureId::BoxCardboardA,
        TextureId::BoxCardboardB,
        TextureId::BoxCardboardC,
    };

    for (std::size_t i = 0; i < sim_.bayDrops.size(); ++i) {
        const BayDrop& drop = sim_.bayDrops[i];
        const Vec3 base = grid_.cellCenter(drop.cell.x, drop.cell.z);
        const int slot = static_cast<int>(i) % cfg::kBayDropVisualLimit;
        const int column = slot % 3;
        const int row = slot / 3;
        const Vec3 center{
            base.x + static_cast<float>(column - 1) * 0.65f,
            cfg::kConveyorBeltY + 0.5f * cfg::kBoxSize[1] +
                static_cast<float>(row) * (cfg::kBoxSize[1] + 0.01f),
            base.z,
        };

        const int variant = static_cast<int>(drop.variant) % 3;
        textures_.bind(kVariants[variant]);
        glColor3f(1.0f, 1.0f, 1.0f);
        drawTexturedBox(center,
                        {cfg::kBoxSize[0], cfg::kBoxSize[1], cfg::kBoxSize[2]},
                        cfg::kPropMetersPerRepeat);
        textures_.unbind();
    }
}

void App::runPathfindingSelfTest() const {
    int failures = 0;

    // Straight horizontal run along the bottom cross-aisle.
    const PathResult straight = findPath(grid_, Int2{0, 11}, Int2{3, 11});
    if (!straight.found || straight.cells.size() != 4 || straight.cost != 3 ||
        !straight.turnPoints.empty()) {
        ++failures;
    }

    // L-shaped route: east along the bottom cross-aisle, then north into the
    // aisle beside the first rack column at x = 3.
    const PathResult corner = findPath(grid_, Int2{0, 11}, Int2{3, 9});
    if (!corner.found || corner.cells.size() != 6 || corner.cost != 5 ||
        corner.turnPoints.size() != 1 || corner.turnPoints[0] != Int2{3, 11}) {
        ++failures;
    }

    // Blocking the corner must force a longer detour that avoids the cell.
    const PathResult blocked =
        findPath(grid_, Int2{0, 11}, Int2{3, 9}, std::vector<Int2>{{3, 11}});
    bool avoidsBlockedCell = blocked.found;
    for (const Int2& cell : blocked.cells) {
        if (cell == Int2{3, 11}) {
            avoidsBlockedCell = false;
            break;
        }
    }
    if (!avoidsBlockedCell || blocked.cost <= corner.cost) {
        ++failures;
    }

    // A rack cell is not a legal goal; an empty path is the correct result.
    const PathResult rackGoal = findPath(grid_, Int2{0, 11}, Int2{1, 2});
    if (!rackGoal.empty()) {
        ++failures;
    }

    // Start == goal is a valid zero-length route with one cell and no turns.
    const PathResult sameCell = findPath(grid_, Int2{0, 11}, Int2{0, 11});
    if (!sameCell.found || sameCell.cells.size() != 1 || sameCell.cost != 0 ||
        !sameCell.turnPoints.empty()) {
        ++failures;
    }

    std::printf("[path] startup self-test: %s (5 cases, %d failure(s))\n",
                failures == 0 ? "PASS" : "FAIL", failures);
    std::fflush(stdout);
    assert(failures == 0);
}

void App::togglePathOverlay() {
    pathOverlay_ = !pathOverlay_;

    if (pathOverlay_) {
        demoPath_ = findPath(grid_,
                             Int2{cfg::kPathDemoStartX, cfg::kPathDemoStartZ},
                             Int2{cfg::kPathDemoGoalX, cfg::kPathDemoGoalZ});
        if (demoPath_.empty()) {
            std::printf("[path] overlay ON: no route from (%d,%d) to (%d,%d)\n",
                        cfg::kPathDemoStartX, cfg::kPathDemoStartZ,
                        cfg::kPathDemoGoalX, cfg::kPathDemoGoalZ);
        } else {
            std::printf("[path] overlay ON: %zu cells, %d steps, %zu turn(s)\n",
                        demoPath_.cells.size(), demoPath_.cost,
                        demoPath_.turnPoints.size());
        }
    } else {
        std::printf("[path] overlay OFF\n");
    }

    std::fflush(stdout);
    updateWindowTitle();
}

void App::drawPath(const std::vector<Int2>& cells,
                   const std::vector<Int2>& turnPoints) const {
    if (cells.empty()) {
        return;
    }

    auto drawStrip = [this, &cells]() {
        glBegin(GL_LINE_STRIP);
        for (const Int2& cell : cells) {
            const Vec3 center = grid_.cellCenter(cell.x, cell.z);
            glVertex3f(center.x, cfg::kPathY, center.z);
        }
        glEnd();
    };

    // Wide translucent halo under a narrow bright core.
    glLineWidth(cfg::kPathGlowLineWidth);
    glColor4fv(cfg::kPathGlowColor);
    drawStrip();

    glLineWidth(cfg::kPathCoreLineWidth);
    glColor4fv(cfg::kPathCoreColor);
    drawStrip();

    if (!turnPoints.empty()) {
        glPointSize(cfg::kPathTurnPointSize);
        glColor4fv(cfg::kPathTurnColor);
        glBegin(GL_POINTS);
        for (const Int2& cell : turnPoints) {
            const Vec3 center = grid_.cellCenter(cell.x, cell.z);
            glVertex3f(center.x, cfg::kPathY, center.z);
        }
        glEnd();
    }

    glPointSize(cfg::kPathEndpointSize);
    const Vec3 startCenter = grid_.cellCenter(cells.front().x, cells.front().z);
    const Vec3 goalCenter = grid_.cellCenter(cells.back().x, cells.back().z);

    glColor4fv(cfg::kPathStartColor);
    glBegin(GL_POINTS);
    glVertex3f(startCenter.x, cfg::kPathY, startCenter.z);
    glEnd();

    glColor4fv(cfg::kPathGoalColor);
    glBegin(GL_POINTS);
    glVertex3f(goalCenter.x, cfg::kPathY, goalCenter.z);
    glEnd();
}

void App::renderPathOverlay() const {
    if (!pathOverlay_) {
        return;
    }

    bool activePath = false;
    for (const Robot& robot : sim_.robots) {
        if (!robot.path.empty() && robot.state != RobotState::Idle) {
            activePath = true;
            break;
        }
    }
    if (!activePath && demoPath_.empty()) {
        return;
    }

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);  // additive glow on the dark floor
    glDepthMask(GL_FALSE);

    if (activePath) {
        for (const Robot& robot : sim_.robots) {
            if (!robot.path.empty() && robot.state != RobotState::Idle) {
                drawPath(robot.path, robot.pathTurnPoints);
            }
        }
    } else {
        drawPath(demoPath_.cells, demoPath_.turnPoints);
    }

    glPointSize(1.0f);
    glLineWidth(1.0f);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 1.0f);
}

void App::onDisplay() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    // Camera::apply() sets viewport, projection and view for this frame.
    camera_.apply(viewportWidth_, viewportHeight_);

    // Phase 11: Update positional audio listener from camera pose
    audio_.updateListener(camera_.currentEye(), camera_.forward(), camera_.up());
    audio_.update(lastFrameDelta_, camera_.currentEye(), sim_.robots, lighting_.emergencyMode());

    // Phase 9: Apply lighting relative to the camera view
    lighting_.apply(camera_.currentEye(), sim_.robots, lastFrameDelta_);

    // Phase 14: Atmospheric fog
    effects_.applyFog(lighting_.emergencyMode());

    // Phase 14: Floor stencil receiver pass
    effects_.renderFloorStencil();

    // Opaque static geometry, light fixtures, inventory boxes and animated belts
    environment_.renderStatic();
    environment_.renderLightFixtures(grid_, lighting_.ceilingLights(), lighting_.emergencyMode());
    environment_.renderInventory(grid_, textures_);
    renderDroppedBoxes();

    // Phase 14: Planar stencil shadows for robots and carried boxes
    effects_.renderPlanarShadows(cfg::kKeyLightPosition, sim_.robots);

    // Phase 12: Render glowing highlight on hovered rack slot
    picker_.renderHoverHighlight(grid_, hoveredSlot_, sim_.timeSeconds);

    environment_.renderAnimated(textures_, sim_.timeSeconds);
    environment_.renderDecals(grid_, textures_);

    // Phase 13/15: Traffic heatmap floor overlay (key G)
    effects_.renderTrafficHeatmap(grid_, traffic_);

    renderPathOverlay();

    // Phase 10: 3D floor selection ring under the selected robot
    const int selectedIdx = camera_.selectedRobotIndex();
    if (selectedIdx >= 0 && selectedIdx < static_cast<int>(sim_.robots.size())) {
        hud_.renderSelectionRing(sim_.robots[selectedIdx], sim_.timeSeconds);
    }

    // Phase 10: Draw robots (skipping chassis if in POV mode for selected robot)
    for (std::size_t i = 0; i < sim_.robots.size(); ++i) {
        const bool isPovSelected = (camera_.mode() == CameraMode::RobotPOV &&
                                    static_cast<int>(i) == selectedIdx);
        drawRobot(sim_.robots[i], textures_, isPovSelected);
    }
    renderDebugOverlay();

    // Phase 14: Transparent effects pass (sweeping light cones, glow billboards, dust motes, dynamic sparks)
    effects_.renderTransparentPass(sim_.robots, sim_.timeSeconds, lighting_.emergencyMode());

    // Disable fog before screen-space 2D overlays
    effects_.disableFog();

    // Phase 10 & 13: Minimap inset, full Digital Twin Dashboard & help overlay
    if (hud_.minimapEnabled()) {
        hud_.renderMinimap(viewportWidth_, viewportHeight_, grid_, sim_.robots,
                           selectedIdx, sim_.timeSeconds);
    }
    if (hud_.hudEnabled()) {
        hud_.renderDashboard(viewportWidth_, viewportHeight_, sim_.timeSeconds, fps_,
                             camera_.modeName(), selectedIdx, sim_.robots, grid_,
                             taskQueue_, stats_, lighting_.ceilingLights(),
                             lighting_.emergencyMode(), taskQueue_.autoEnabled(),
                             effects_.shadowsEnabled(), effects_.fogEnabled(),
                             simSpeed_, simPaused_);
    }
    if (hud_.helpEnabled()) {
        hud_.renderHelpOverlay(viewportWidth_, viewportHeight_);
    }

    glutSwapBuffers();

    // The first present can stall the driver for a few hundred ms. Do not
    // charge that to the simulation; restart the frame timer after warm-up.
    if (firstDisplay_) {
        firstDisplay_ = false;
        const double warmupEnd = nowSeconds();
        lastFrameTime_ = warmupEnd;
        fpsWindowStart_ = warmupEnd;
        fpsFrames_ = 0;
    }

    ++framesRendered_;
    ++fpsFrames_;
    const double now = nowSeconds();
    const double elapsed = now - fpsWindowStart_;
    if (elapsed >= cfg::kFpsUpdateInterval) {
        fps_ = static_cast<double>(fpsFrames_) / elapsed;
        fpsFrames_ = 0;
        fpsWindowStart_ = now;
        updateWindowTitle();
    }

    if (frameLimit_ > 0 && framesRendered_ >= frameLimit_) {
        std::printf("[smoke] rendered %d frames; exiting\n", framesRendered_);
        std::fflush(stdout);
        requestExit();
    }
}

void App::updateWindowTitle() {
    char title[256];
    const char* pathTag = pathOverlay_ ? " | Path" : "";
    const char* emergTag = lighting_.emergencyMode() ? " | [EMERGENCY]" : "";
    const char* ceilTag = !lighting_.ceilingLights() ? " | Lights OFF" : "";
    char speedTag[32] = "";
    if (simPaused_) {
        std::snprintf(speedTag, sizeof(speedTag), " | PAUSED");
    } else if (std::fabs(simSpeed_ - 1.0f) > 0.01f) {
        std::snprintf(speedTag, sizeof(speedTag), " | %.2fx", simSpeed_);
    }
    std::snprintf(title, sizeof(title),
                  "%s | %.0f FPS | sim %.1f s%s | %s (R#%d / %zu)%s%s%s",
                  cfg::kWindowTitle,
                  fps_,
                  sim_.timeSeconds,
                  speedTag,
                  camera_.modeName(),
                  camera_.selectedRobotIndex() + 1,
                  sim_.robots.size(),
                  pathTag,
                  ceilTag,
                  emergTag);
    glutSetWindowTitle(title);
}

void App::onKeyboard(unsigned char key) {
    const bool shift = (glutGetModifiers() & GLUT_ACTIVE_SHIFT) != 0;
    input_.onKeyDown(key, shift);

    switch (key) {
        case 27:  // ESC
            std::printf("[app] ESC pressed; exiting\n");
            std::fflush(stdout);
            requestExit();
            break;
        case '1':
            setCameraMode(CameraMode::Overview);
            break;
        case '2':
            setCameraMode(CameraMode::RobotPOV);
            break;
        case '3':
            setCameraMode(CameraMode::Chase);
            break;
        case '4':
            setCameraMode(CameraMode::FreeFly);
            break;
        case '5':
            setCameraMode(CameraMode::Flythrough);
            break;
        case '\t':
            camera_.cycleSelectedRobot(shift, static_cast<int>(sim_.robots.size()));
            std::printf("[app] selected robot #%d\n", camera_.selectedRobotIndex() + 1);
            std::fflush(stdout);
            updateWindowTitle();
            break;
        case 'l':
        case 'L':
            lighting_.toggleCeilingLights();
            updateWindowTitle();
            break;
        case 'e':
        case 'E':
            lighting_.toggleEmergencyMode();
            logEvent(lighting_.emergencyMode() ? EventSeverity::Alert : EventSeverity::Success,
                     lighting_.emergencyMode() ? "EMERGENCY ALARM ACTIVATED" : "Normal operations resumed");
            updateWindowTitle();
            break;
        case 'f':
        case 'F':
            toggleFog();
            break;
        case 'x':
        case 'X':
            toggleShadows();
            break;
        case 'g':
        case 'G':
            toggleHeatmap();
            break;
        case 'm':
        case 'M':
            hud_.toggleMinimap();
            std::printf("[hud] minimap %s\n", hud_.minimapEnabled() ? "ON" : "OFF");
            std::fflush(stdout);
            logEvent(EventSeverity::Info, hud_.minimapEnabled() ? "Minimap schematic DISPLAYED" : "Minimap schematic HIDDEN");
            break;
        case 'd':
        case 'D':
            debugOverlay_ = !debugOverlay_;
            std::printf("[app] debug overlay %s\n", debugOverlay_ ? "ON" : "OFF");
            std::fflush(stdout);
            break;
        case 't':
        case 'T':
            togglePathOverlay();
            break;
        case 'o':
        case 'O':
            taskQueue_.setAutoEnabled(!taskQueue_.autoEnabled());
            audio_.playUIClick();
            std::printf("[orders] auto orders %s (%.2f orders/s)\n",
                        taskQueue_.autoEnabled() ? "ON" : "OFF",
                        taskQueue_.autoRate());
            std::fflush(stdout);
            logEvent(EventSeverity::Info, taskQueue_.autoEnabled() ? "Auto order dispatcher ENABLED" : "Auto order dispatcher PAUSED");
            break;
        case 'b':
        case 'B':
            toggleSelectedRobotBroken();
            break;
        case 'c':
        case 'C':
            sendSelectedRobotToCharger();
            break;
        case '+':
        case '=':
            addRobot();
            break;
        case '-':
        case '_':
            removeRobot();
            break;
        case '[':
            decreaseSimSpeed();
            break;
        case ']':
            increaseSimSpeed();
            break;
        case 'p':
        case 'P':
            toggleSimPause();
            break;
        case 'h':
        case 'H':
            hud_.toggleHUD();
            audio_.playUIClick();
            std::printf("[hud] status HUD %s\n", hud_.hudEnabled() ? "ON" : "OFF");
            std::fflush(stdout);
            logEvent(EventSeverity::Info, hud_.hudEnabled() ? "Digital twin HUD ENABLED" : "Digital twin HUD HIDDEN");
            break;
        case 'n':
        case 'N':
            audio_.toggleMute();
            break;
        case ',':
            audio_.volumeDown();
            break;
        case '.':
            audio_.volumeUp();
            break;
        case ' ':
            enqueueManualOrder();
            audio_.playUIClick();
            break;
        default:
            break;
    }
}

void App::onKeyboardUp(unsigned char key) {
    const bool shift = (glutGetModifiers() & GLUT_ACTIVE_SHIFT) != 0;
    input_.onKeyUp(key, shift);
}

void App::onSpecialKeyDown(int key) {
    input_.onSpecialKeyDown(key);

    switch (key) {
        case GLUT_KEY_F1:
            hud_.toggleHelp();
            audio_.playUIClick();
            std::printf("[app] help overlay %s\n", hud_.helpEnabled() ? "ON" : "OFF");
            std::fflush(stdout);
            break;
        case GLUT_KEY_F11:
            glutFullScreenToggle();
            audio_.playUIClick();
            break;
        default:
            break;
    }
}

void App::onSpecialKeyUp(int key) {
    input_.onSpecialKeyUp(key);
}

void App::onMouse(int button, int state, int x, int y) {
    input_.onMouse(button, state, x, y);

    if (button == GLUT_LEFT_BUTTON) {
        if (state == GLUT_DOWN) {
            leftMouseDown_ = true;
            leftClickStartX_ = x;
            leftClickStartY_ = y;
            isLeftDragging_ = false;
        } else if (state == GLUT_UP) {
            if (leftMouseDown_ && !isLeftDragging_) {
                handleMouseClick(x, y);
            }
            leftMouseDown_ = false;
            isLeftDragging_ = false;
        }
    }
}

void App::onMouseMotion(int x, int y) {
    input_.onMouseMotion(x, y);

    if (leftMouseDown_) {
        const int dx = std::abs(x - leftClickStartX_);
        const int dy = std::abs(y - leftClickStartY_);
        if (dx > cfg::kMouseDragThresholdPixels || dy > cfg::kMouseDragThresholdPixels) {
            isLeftDragging_ = true;
        }
    }
}

void App::onMousePassiveMotion(int x, int y) {
    input_.onMousePassiveMotion(x, y);

    // Throttle hover picking to prevent synchronous GPU readback pipeline stalls (max 15 Hz)
    const double now = nowSeconds();
    if (now - lastHoverPickTime_ >= 0.066) {
        if (std::abs(x - lastHoverX_) > 2 || std::abs(y - lastHoverY_) > 2) {
            lastHoverPickTime_ = now;
            lastHoverX_ = x;
            lastHoverY_ = y;
            hoveredSlot_ = picker_.pickAt(x, y, viewportWidth_, viewportHeight_, grid_, sim_.robots);
        }
    }
}

void App::onMouseWheel(int direction) {
    input_.onMouseWheel(direction);
}

void App::setCameraMode(CameraMode mode) {
    if (camera_.mode() == mode) {
        return;
    }
    camera_.setMode(mode);
    std::printf("[app] camera: %s\n", camera_.modeName());
    std::fflush(stdout);
    updateWindowTitle();
}

void App::renderDebugOverlay() const {
    if (!debugOverlay_) {
        return;
    }

    const float gridWidth = static_cast<float>(cfg::kGridWidth) * cfg::kCellSize;
    const float gridDepth = static_cast<float>(cfg::kGridHeight) * cfg::kCellSize;

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);

    glLineWidth(cfg::kDebugGridLineWidth);
    glColor3fv(cfg::kDebugGridColor);
    glBegin(GL_LINES);
    for (int i = 0; i <= cfg::kGridWidth; ++i) {
        const float x = static_cast<float>(i) * cfg::kCellSize;
        glVertex3f(x, cfg::kDebugGridY, 0.0f);
        glVertex3f(x, cfg::kDebugGridY, gridDepth);
    }
    for (int j = 0; j <= cfg::kGridHeight; ++j) {
        const float z = static_cast<float>(j) * cfg::kCellSize;
        glVertex3f(0.0f, cfg::kDebugGridY, z);
        glVertex3f(gridWidth, cfg::kDebugGridY, z);
    }
    glEnd();

    // World axes at the warehouse origin: X red, Y green, Z blue.
    glLineWidth(cfg::kDebugAxisLineWidth);
    glBegin(GL_LINES);
    glColor3fv(cfg::kDebugAxisXColor);
    glVertex3f(0.0f, cfg::kDebugAxisY, 0.0f);
    glVertex3f(cfg::kDebugAxisLength, cfg::kDebugAxisY, 0.0f);

    glColor3fv(cfg::kDebugAxisYColor);
    glVertex3f(0.0f, 0.0f, 0.0f);
    glVertex3f(0.0f, cfg::kDebugAxisLength, 0.0f);

    glColor3fv(cfg::kDebugAxisZColor);
    glVertex3f(0.0f, cfg::kDebugAxisY, 0.0f);
    glVertex3f(0.0f, cfg::kDebugAxisY, cfg::kDebugAxisLength);
    glEnd();

    glLineWidth(1.0f);
    glEnable(GL_LIGHTING);
}

void App::requestExit() {
    if (exitRequested_) {
        return;
    }
    exitRequested_ = true;
    glutLeaveMainLoop();
}

void App::setFrameLimit(int frames) {
    frameLimit_ = std::max(0, frames);
}

void App::setStressMode(bool enabled, int seconds) {
    stressMode_ = enabled;
    stressDurationSeconds_ = std::max(1, seconds);
}

void App::assertNoOverlaps() const {
#ifndef NDEBUG

    for (std::size_t i = 0; i < sim_.robots.size(); ++i) {
        const Robot& a = sim_.robots[i];
        assert(reservations_.owner(a.cell) == a.id);
        for (std::size_t j = i + 1; j < sim_.robots.size(); ++j) {
            const Robot& b = sim_.robots[j];
            if (a.cell == b.cell) {
                std::fprintf(stderr,
                             "[assert] robots #%d and #%d overlap at cell "
                             "(%d,%d)\n",
                             a.id, b.id, a.cell.x, a.cell.z);
                assert(false);
            }
        }
    }
#endif
}

void App::logSummary() const {
    const double wallSeconds = firstIdle_ ? 0.0 : nowSeconds() - startTime_;
    const double ratio = wallSeconds > 1e-6 ? sim_.timeSeconds / wallSeconds : 0.0;
    std::printf("[app] closed: wall %.2f s, sim %.2f s (%.2fx real time), %llu ticks, %d frames\n",
                wallSeconds, sim_.timeSeconds, ratio, stepClock_.ticks(), framesRendered_);
    std::printf("[app] fleet: %d robots%s; tasks: done %d, active %d, pending "
                "%d, failed %d; avg %.1f s, %.1f orders/min, util %.0f%%\n",
                robotCount_, stressMode_ ? " (stress)" : "",
                taskQueue_.doneCount(), taskQueue_.activeCount(),
                taskQueue_.pendingCount(), taskQueue_.failedCount(),
                stats_.averageCompletionSeconds(),
                stats_.ordersPerMinute(sim_.timeSeconds),
                stats_.utilization() * 100.0);
    std::fflush(stdout);
}

void App::setupMenus() {
    s_currentApp = this;

    const int camMenu = glutCreateMenu(menuCallback);
    glutAddMenuEntry("1: Overview Orbit", cfg::kMenuCamOverview);
    glutAddMenuEntry("2: Robot POV", cfg::kMenuCamPOV);
    glutAddMenuEntry("3: Robot Chase", cfg::kMenuCamChase);
    glutAddMenuEntry("4: Free-Fly 6DOF", cfg::kMenuCamFreeFly);
    glutAddMenuEntry("5: Flythrough Spline", cfg::kMenuCamFlythrough);

    const int fleetMenu = glutCreateMenu(menuCallback);
    glutAddMenuEntry("Cycle Robot (TAB)", cfg::kMenuCycleRobot);
    glutAddMenuEntry("Cycle Robot Back (Shift+TAB)", cfg::kMenuCycleRobotBack);
    glutAddMenuEntry("Queue Random Order (SPACE)", cfg::kMenuDispatchOrder);
    glutAddMenuEntry("Toggle Auto Orders (O)", cfg::kMenuToggleAutoOrders);
    glutAddMenuEntry("Break / Repair Selected (B)", cfg::kMenuToggleBreak);
    glutAddMenuEntry("Send Selected to Charger (C)", cfg::kMenuSendToCharger);
    glutAddMenuEntry("Add Robot (+)", cfg::kMenuAddRobot);
    glutAddMenuEntry("Remove Robot (-)", cfg::kMenuRemoveRobot);

    const int simMenu = glutCreateMenu(menuCallback);
    glutAddMenuEntry("Sim Speed Up (])", cfg::kMenuSimSpeedUp);
    glutAddMenuEntry("Sim Speed Down ([)", cfg::kMenuSimSpeedDown);
    glutAddMenuEntry("Pause / Resume (P)", cfg::kMenuSimPause);

    const int dispMenu = glutCreateMenu(menuCallback);
    glutAddMenuEntry("Toggle Minimap (M)", cfg::kMenuToggleMinimap);
    glutAddMenuEntry("Toggle Status HUD (H)", cfg::kMenuToggleHUD);
    glutAddMenuEntry("Toggle Planar Shadows (X)", cfg::kMenuToggleShadows);
    glutAddMenuEntry("Toggle Atmospheric Fog (F)", cfg::kMenuToggleFog);
    glutAddMenuEntry("Toggle Traffic Heatmap (G)", cfg::kMenuToggleHeatmap);
    glutAddMenuEntry("Toggle Path Overlay (T)", cfg::kMenuTogglePath);
    glutAddMenuEntry("Toggle Debug Grid (D)", cfg::kMenuToggleDebug);
    glutAddMenuEntry("Toggle Ceiling Lights (L)", cfg::kMenuToggleLights);
    glutAddMenuEntry("Toggle Emergency Mode (E)", cfg::kMenuToggleEmergency);

    const int audioMenu = glutCreateMenu(menuCallback);
    glutAddMenuEntry("Mute / Unmute (N)", cfg::kMenuAudioMute);
    glutAddMenuEntry("Volume Up (.)", cfg::kMenuAudioVolUp);
    glutAddMenuEntry("Volume Down (,)", cfg::kMenuAudioVolDown);

    const int mainMenu = glutCreateMenu(menuCallback);
    glutAddSubMenu("Cameras", camMenu);
    glutAddSubMenu("Fleet & Orders", fleetMenu);
    glutAddSubMenu("Simulation Control", simMenu);
    glutAddSubMenu("Display & Environment", dispMenu);
    glutAddSubMenu("Audio", audioMenu);
    glutAddMenuEntry("Toggle Help (F1)", cfg::kMenuToggleHelp);
    glutAddMenuEntry("Toggle Fullscreen (F11)", cfg::kMenuToggleFullscreen);
    glutAddMenuEntry("Exit (ESC)", cfg::kMenuExit);

    glutAttachMenu(GLUT_RIGHT_BUTTON);
    (void)mainMenu;
}

void App::onMenu(int option) {
    switch (option) {
        case cfg::kMenuCamOverview:
            setCameraMode(CameraMode::Overview);
            audio_.playUIClick();
            break;
        case cfg::kMenuCamPOV:
            setCameraMode(CameraMode::RobotPOV);
            audio_.playUIClick();
            break;
        case cfg::kMenuCamChase:
            setCameraMode(CameraMode::Chase);
            audio_.playUIClick();
            break;
        case cfg::kMenuCamFreeFly:
            setCameraMode(CameraMode::FreeFly);
            audio_.playUIClick();
            break;
        case cfg::kMenuCamFlythrough:
            setCameraMode(CameraMode::Flythrough);
            audio_.playUIClick();
            break;
        case cfg::kMenuCycleRobot:
            camera_.cycleSelectedRobot(false, static_cast<int>(sim_.robots.size()));
            audio_.playUIClick();
            updateWindowTitle();
            break;
        case cfg::kMenuCycleRobotBack:
            camera_.cycleSelectedRobot(true, static_cast<int>(sim_.robots.size()));
            audio_.playUIClick();
            updateWindowTitle();
            break;
        case cfg::kMenuDispatchOrder:
            enqueueManualOrder();
            audio_.playUIClick();
            break;
        case cfg::kMenuToggleAutoOrders:
            taskQueue_.setAutoEnabled(!taskQueue_.autoEnabled());
            audio_.playUIClick();
            std::printf("[orders] auto orders %s (%.2f orders/s)\n",
                        taskQueue_.autoEnabled() ? "ON" : "OFF",
                        taskQueue_.autoRate());
            std::fflush(stdout);
            break;
        case cfg::kMenuToggleBreak:
            toggleSelectedRobotBroken();
            break;
        case cfg::kMenuSendToCharger:
            sendSelectedRobotToCharger();
            break;
        case cfg::kMenuAddRobot:
            addRobot();
            break;
        case cfg::kMenuRemoveRobot:
            removeRobot();
            break;
        case cfg::kMenuSimSpeedUp:
            increaseSimSpeed();
            break;
        case cfg::kMenuSimSpeedDown:
            decreaseSimSpeed();
            break;
        case cfg::kMenuSimPause:
            toggleSimPause();
            break;
        case cfg::kMenuToggleMinimap:
            hud_.toggleMinimap();
            audio_.playUIClick();
            break;
        case cfg::kMenuToggleHUD:
            hud_.toggleHUD();
            audio_.playUIClick();
            break;
        case cfg::kMenuToggleShadows:
            toggleShadows();
            break;
        case cfg::kMenuToggleFog:
            toggleFog();
            break;
        case cfg::kMenuToggleHeatmap:
            toggleHeatmap();
            break;
        case cfg::kMenuTogglePath:
            togglePathOverlay();
            audio_.playUIClick();
            break;
        case cfg::kMenuToggleDebug:
            debugOverlay_ = !debugOverlay_;
            audio_.playUIClick();
            break;
        case cfg::kMenuToggleLights:
            lighting_.toggleCeilingLights();
            audio_.playUIClick();
            updateWindowTitle();
            break;
        case cfg::kMenuToggleEmergency:
            lighting_.toggleEmergencyMode();
            audio_.playUIClick();
            updateWindowTitle();
            break;
        case cfg::kMenuAudioMute:
            audio_.toggleMute();
            break;
        case cfg::kMenuAudioVolUp:
            audio_.volumeUp();
            break;
        case cfg::kMenuAudioVolDown:
            audio_.volumeDown();
            break;
        case cfg::kMenuToggleHelp:
            hud_.toggleHelp();
            audio_.playUIClick();
            break;
        case cfg::kMenuToggleFullscreen:
            glutFullScreenToggle();
            audio_.playUIClick();
            break;
        case cfg::kMenuExit:
            requestExit();
            break;
        default:
            break;
    }
}

void App::handleMouseClick(int x, int y) {
    if (hud_.helpEnabled()) {
        hud_.toggleHelp();
        audio_.playUIClick();
        return;
    }

    // 1. Check if user clicked on a robot card in the bottom Fleet Bar
    const int fleetBot = hud_.getClickedFleetBarRobot(x, y, viewportWidth_, viewportHeight_, static_cast<int>(sim_.robots.size()));
    if (fleetBot >= 0) {
        camera_.setSelectedRobotIndex(fleetBot, static_cast<int>(sim_.robots.size()));
        audio_.playUIClick();
        char msg[96];
        std::snprintf(msg, sizeof(msg), "Selected Robot #%d via Fleet Bar", fleetBot + 1);
        logEvent(EventSeverity::Info, msg);
        std::printf("[fleet] clicked Fleet Bar tile -> selected robot #%d\n", fleetBot + 1);
        std::fflush(stdout);
        updateWindowTitle();
        return;
    }

    // 2. 3D Picking pass for rack slots and robot models
    const PickResult picked = picker_.pickAt(x, y, viewportWidth_, viewportHeight_, grid_, sim_.robots);
    if (picked.type == PickTargetType::RackSlot) {
        const Slot& s = grid_.slot(picked.rackCell.x, picked.rackCell.z, picked.rackLevel);
        if (s.occupied && !s.reserved) {
            const int taskId = taskQueue_.enqueueSpecificPick(grid_, picked.rackCell, picked.rackLevel, sim_.timeSeconds, true);
            if (taskId > 0) {
                audio_.playUIClick();
                std::printf("[pick] user clicked rack slot R(%d,%d,L%d) -> order #%d queued!\n",
                            picked.rackCell.x, picked.rackCell.z, picked.rackLevel, taskId);
                char msg[96];
                std::snprintf(msg, sizeof(msg), "Manual pick order #%d queued for R(%d,%d,L%d)",
                              taskId, picked.rackCell.x, picked.rackCell.z, picked.rackLevel);
                logEvent(EventSeverity::Info, msg);
            }
        } else if (s.reserved) {
            std::printf("[pick] rack slot R(%d,%d,L%d) is already reserved\n",
                        picked.rackCell.x, picked.rackCell.z, picked.rackLevel);
            logEvent(EventSeverity::Warning, "Rack slot is already reserved");
        } else {
            std::printf("[pick] rack slot R(%d,%d,L%d) is empty (level %d)\n",
                        picked.rackCell.x, picked.rackCell.z, picked.rackLevel, picked.rackLevel);
            logEvent(EventSeverity::Info, "Rack slot is empty");
        }
        std::fflush(stdout);
    } else if (picked.type == PickTargetType::Robot) {
        camera_.setSelectedRobotIndex(picked.robotIndex, static_cast<int>(sim_.robots.size()));
        audio_.playUIClick();
        std::printf("[pick] user clicked robot #%d -> selected!\n", picked.robotIndex + 1);
        std::fflush(stdout);
        char msg[96];
        std::snprintf(msg, sizeof(msg), "Selected Robot #%d via direct viewport click", picked.robotIndex + 1);
        logEvent(EventSeverity::Info, msg);
        updateWindowTitle();
    }
}

void App::toggleSelectedRobotBroken() {
    const int idx = camera_.selectedRobotIndex();
    if (idx < 0 || idx >= static_cast<int>(sim_.robots.size())) {
        return;
    }
    Robot& robot = sim_.robots[idx];
    char msg[96];
    if (robot.state != RobotState::Broken) {
        robot.state = RobotState::Broken;
        robot.speed = 0.0f;
        robot.path.clear();
        robot.pathTurnPoints.clear();
        robot.pathIdx = 0;
        reservations_.releaseAllExcept(robot.id, robot.cell);
        reservations_.setStationary(robot.id, robot.cell, true);
        if (robot.taskId >= 0) {
            taskQueue_.onFailed(robot.taskId, grid_, sim_.timeSeconds);
            robot.taskId = -1;
            robot.carrying = false;
        }
        std::printf("[fleet] robot #%d BROKEN! Stopped at cell (%d,%d)\n",
                    robot.id, robot.cell.x, robot.cell.z);
        std::snprintf(msg, sizeof(msg), "Robot #%d BROKEN by operator [B]", robot.id);
        logEvent(EventSeverity::Alert, msg);
    } else {
        robot.state = RobotState::Idle;
        robot.replanCount = 0;
        robot.waitTimer = 0.0f;
        reservations_.setStationary(robot.id, robot.cell, false);
        reservations_.seed(robot.id, robot.cell);
        std::printf("[fleet] robot #%d REPAIRED! Resuming operations at (%d,%d)\n",
                    robot.id, robot.cell.x, robot.cell.z);
        std::snprintf(msg, sizeof(msg), "Robot #%d REPAIRED and online [B]", robot.id);
        logEvent(EventSeverity::Success, msg);
    }
    std::fflush(stdout);
    audio_.playUIClick();
    updateWindowTitle();
}

void App::sendSelectedRobotToCharger() {
    const int idx = camera_.selectedRobotIndex();
    if (idx < 0 || idx >= static_cast<int>(sim_.robots.size())) {
        return;
    }
    Robot& robot = sim_.robots[idx];
    if (robot.state == RobotState::Broken) {
        logEvent(EventSeverity::Alert, "Cannot send broken robot to charger; repair first [B]");
        return;
    }
    if (robot.taskId >= 0) {
        taskQueue_.onFailed(robot.taskId, grid_, sim_.timeSeconds);
        robot.taskId = -1;
        robot.carrying = false;
    }
    // Set battery to 15% to trigger charging test flow
    robot.battery = 0.15f;
    const Int2 charger = findNearestFreeCharger(robot, grid_, sim_.robots, &reservations_);
    if (charger.x >= 0) {
        sendRobotToCharger(robot, grid_, charger, &reservations_);
        char msg[96];
        std::snprintf(msg, sizeof(msg), "Robot #%d dispatched to charger (%d,%d) at 15%% battery [C]",
                      robot.id, charger.x, charger.z);
        logEvent(EventSeverity::Warning, msg);
    } else {
        logEvent(EventSeverity::Alert, "All chargers are currently occupied!");
    }
    audio_.playUIClick();
    updateWindowTitle();
}

void App::addRobot() {
    if (static_cast<int>(sim_.robots.size()) >= cfg::kMaxFleetRobots) {
        logEvent(EventSeverity::Alert, "Fleet capacity limit reached (max 20 robots)");
        return;
    }

    // Search parking cells first
    Int2 spawnCell{-1, -1};
    for (int i = 0; i < cfg::kParkingCellCount; ++i) {
        const Int2 cell{cfg::kParkingCells[i][0], cfg::kParkingCells[i][1]};
        bool occupied = false;
        for (const Robot& r : sim_.robots) {
            if (r.cell == cell || r.nextCell == cell) {
                occupied = true;
                break;
            }
        }
        if (!occupied && !reservations_.isStationary(cell)) {
            spawnCell = cell;
            break;
        }
    }

    // Search aisles if parking full
    if (spawnCell.x < 0) {
        for (int z = 1; z < grid_.height() - 1; ++z) {
            for (int x = 1; x < grid_.width() - 1; ++x) {
                if (grid_.cellAt(x, z) != Cell::Aisle) continue;
                const Int2 cell{x, z};
                bool occupied = false;
                for (const Robot& r : sim_.robots) {
                    if (r.cell == cell || r.nextCell == cell) {
                        occupied = true;
                        break;
                    }
                }
                if (!occupied && !reservations_.isStationary(cell)) {
                    spawnCell = cell;
                    break;
                }
            }
            if (spawnCell.x >= 0) break;
        }
    }

    if (spawnCell.x < 0) {
        logEvent(EventSeverity::Alert, "No free aisle cell available to spawn robot");
        return;
    }

    Robot newRobot;
    const int newId = nextRobotId_++;
    initRobot(newRobot, newId, spawnCell, grid_, 0.0f);
    newRobot.homeCell = spawnCell;
    newRobot.battery = 0.95f;
    reservations_.tryLock(newRobot.id, spawnCell, true);
    sim_.robots.push_back(newRobot);

    const Vec3 pos = grid_.cellCenter(spawnCell.x, spawnCell.z);
    effects_.triggerSpawnEffect(pos);

    traffic_.reset(grid_, static_cast<int>(sim_.robots.size()));

    char msg[96];
    std::snprintf(msg, sizeof(msg), "Robot #%d ADDED to fleet [+] (Total: %zu)", newId, sim_.robots.size());
    std::printf("[fleet] %s\n", msg);
    std::fflush(stdout);
    logEvent(EventSeverity::Info, msg);
    audio_.playUIClick();
    updateWindowTitle();
}

void App::removeRobot() {
    if (sim_.robots.size() <= 1) {
        logEvent(EventSeverity::Alert, "Cannot remove robot: fleet must retain at least 1 robot");
        return;
    }

    int removeIdx = -1;
    const int selectedIdx = camera_.selectedRobotIndex();
    if (selectedIdx >= 0 && selectedIdx < static_cast<int>(sim_.robots.size())) {
        if (sim_.robots[selectedIdx].state == RobotState::Idle && !sim_.robots[selectedIdx].carrying) {
            removeIdx = selectedIdx;
        }
    }

    if (removeIdx < 0) {
        for (int i = static_cast<int>(sim_.robots.size()) - 1; i >= 0; --i) {
            if (sim_.robots[i].state == RobotState::Idle && !sim_.robots[i].carrying) {
                removeIdx = i;
                break;
            }
        }
    }

    if (removeIdx < 0) {
        logEvent(EventSeverity::Alert, "Cannot remove robot: all robots are currently active/busy [-]");
        return;
    }

    const Robot& robot = sim_.robots[removeIdx];
    const int removedId = robot.id;
    const Vec3 pos = robot.pos;

    effects_.triggerDespawnEffect(pos);

    reservations_.releaseAll(removedId);
    sim_.robots.erase(sim_.robots.begin() + removeIdx);

    if (selectedIdx >= static_cast<int>(sim_.robots.size())) {
        camera_.setSelectedRobotIndex(static_cast<int>(sim_.robots.size()) - 1, static_cast<int>(sim_.robots.size()));
    } else if (selectedIdx == removeIdx) {
        camera_.setSelectedRobotIndex(std::max(0, removeIdx - 1), static_cast<int>(sim_.robots.size()));
    }

    traffic_.reset(grid_, static_cast<int>(sim_.robots.size()));

    char msg[96];
    std::snprintf(msg, sizeof(msg), "Robot #%d REMOVED from fleet [-] (Total: %zu)", removedId, sim_.robots.size());
    std::printf("[fleet] %s\n", msg);
    std::fflush(stdout);
    logEvent(EventSeverity::Info, msg);
    audio_.playUIClick();
    updateWindowTitle();
}

void App::decreaseSimSpeed() {
    if (simSpeed_ > 4.0f + 1e-3f) {
        simSpeed_ = 4.0f;
    } else if (simSpeed_ > 2.0f + 1e-3f) {
        simSpeed_ = 2.0f;
    } else if (simSpeed_ > 1.0f + 1e-3f) {
        simSpeed_ = 1.0f;
    } else if (simSpeed_ > 0.5f + 1e-3f) {
        simSpeed_ = 0.5f;
    } else {
        simSpeed_ = 0.25f;
    }
    audio_.playUIClick();
    char msg[64];
    std::snprintf(msg, sizeof(msg), "Sim speed: %.2fx [[]", simSpeed_);
    std::printf("[sim] %s\n", msg);
    std::fflush(stdout);
    logEvent(EventSeverity::Info, msg);
    updateWindowTitle();
}

void App::increaseSimSpeed() {
    if (simSpeed_ < 0.5f - 1e-3f) {
        simSpeed_ = 0.5f;
    } else if (simSpeed_ < 1.0f - 1e-3f) {
        simSpeed_ = 1.0f;
    } else if (simSpeed_ < 2.0f - 1e-3f) {
        simSpeed_ = 2.0f;
    } else if (simSpeed_ < 4.0f - 1e-3f) {
        simSpeed_ = 4.0f;
    } else {
        simSpeed_ = 8.0f;
    }
    audio_.playUIClick();
    char msg[64];
    std::snprintf(msg, sizeof(msg), "Sim speed: %.2fx []]", simSpeed_);
    std::printf("[sim] %s\n", msg);
    std::fflush(stdout);
    logEvent(EventSeverity::Info, msg);
    updateWindowTitle();
}

void App::toggleSimPause() {
    simPaused_ = !simPaused_;
    audio_.playUIClick();
    std::printf("[sim] %s\n", simPaused_ ? "PAUSED" : "RESUMED");
    std::fflush(stdout);
    logEvent(EventSeverity::Info, simPaused_ ? "Simulation PAUSED [P]" : "Simulation RESUMED [P]");
    updateWindowTitle();
}

void App::updateFleetBatteryAndCharging(double dt) {
    (void)dt;
    for (Robot& robot : sim_.robots) {
        if (robot.state == RobotState::Broken) {
            continue;
        }

        // Low battery handling (< 20%)
        if (robot.battery < cfg::kRobotLowBatteryThreshold) {
            if (robot.state == RobotState::Charging || robot.state == RobotState::ToCharger) {
                continue;
            }

            // If robot is carrying a parcel, let it complete delivery to bay
            if (robot.carrying) {
                continue;
            }

            // If robot had an unpicked task, return it to task queue
            if (robot.taskId >= 0) {
                const int abandonedTask = robot.taskId;
                taskQueue_.onFailed(abandonedTask, grid_, sim_.timeSeconds);
                robot.taskId = -1;
                robot.carrying = false;
                char msg[96];
                std::snprintf(msg, sizeof(msg), "Robot #%d LOW BATTERY (%.0f%%) - order #%d returned to queue",
                              robot.id, robot.battery * 100.0f, abandonedTask);
                logEvent(EventSeverity::Warning, msg);
            }

            // Lower lift before traveling if raised
            if (robot.liftHeight > cfg::kRobotLiftMin + 0.05f) {
                robot.targetLift = cfg::kRobotLiftMin;
                robot.state = RobotState::LiftDown;
                continue;
            }

            // Route to nearest free charger
            const Int2 charger = findNearestFreeCharger(robot, grid_, sim_.robots, &reservations_);
            if (charger.x >= 0) {
                if (sendRobotToCharger(robot, grid_, charger, &reservations_)) {
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Robot #%d LOW BATTERY (%.0f%%) -> heading to charger (%d,%d)",
                                  robot.id, robot.battery * 100.0f, charger.x, charger.z);
                    logEvent(EventSeverity::Warning, msg);
                }
            }
        }
    }
}

void App::toggleFog() {
    effects_.toggleFog();
    audio_.playUIClick();
    const bool on = effects_.fogEnabled();
    std::printf("[effects] atmospheric fog %s\n", on ? "ON" : "OFF");
    std::fflush(stdout);
    logEvent(EventSeverity::Info, on ? "Atmospheric fog ENABLED [F]" : "Atmospheric fog DISABLED [F]");
}

void App::toggleShadows() {
    effects_.toggleShadows();
    audio_.playUIClick();
    const bool on = effects_.shadowsEnabled();
    std::printf("[effects] planar stencil shadows %s\n", on ? "ON" : "OFF");
    std::fflush(stdout);
    logEvent(EventSeverity::Info, on ? "Planar stencil shadows ENABLED [X]" : "Planar stencil shadows DISABLED [X]");
}

void App::toggleHeatmap() {
    effects_.toggleHeatmap();
    audio_.playUIClick();
    const bool on = effects_.heatmapEnabled();
    std::printf("[effects] traffic heatmap %s\n", on ? "ON" : "OFF");
    std::fflush(stdout);
    logEvent(EventSeverity::Info, on ? "Traffic heatmap overlay ENABLED [G]" : "Traffic heatmap overlay DISABLED [G]");
}

void App::logEvent(EventSeverity severity, const char* text) {
    hud_.addEvent(sim_.timeSeconds, severity, text);
}
