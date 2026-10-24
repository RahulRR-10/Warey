// app.cpp
// Application loop plus the Phase 3 warehouse, Phase 5 path overlay and Phase 6
// autonomous shuttle robot task.
#include "app.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <random>
#include <utility>

#include "render/draw_utils.h"
#include "render/robot_model.h"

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

}  // namespace

App::App()
    : stepClock_(cfg::kSimDt, cfg::kMaxFrameDelta, cfg::kMaxSimStepsPerFrame),
      rng_(cfg::kRobotRandomSeed) {}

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
    initializeRobot();

    const GLubyte* version = glGetString(GL_VERSION);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    GLint stencilBits = 0;
    GLint sampleCount = 0;
    GLint sampleBuffers = 0;
    glGetIntegerv(GL_STENCIL_BITS, &stencilBits);
    glGetIntegerv(GL_SAMPLES, &sampleCount);
    glGetIntegerv(GL_SAMPLE_BUFFERS, &sampleBuffers);

    std::printf("[init] OpenGL version : %s\n", version ? reinterpret_cast<const char*>(version) : "unknown");
    std::printf("[init] Renderer       : %s\n", renderer ? reinterpret_cast<const char*>(renderer) : "unknown");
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

    // Temporary warehouse lighting. Phase 9 replaces this with LightManager
    // (camera-relative light setup, headlights, beacons, emergency mode).
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glLightfv(GL_LIGHT0, GL_POSITION, cfg::kKeyLightPosition);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, cfg::kKeyLightDiffuse);
    glEnable(GL_LIGHT1);
    glLightfv(GL_LIGHT1, GL_POSITION, cfg::kFillLightPosition);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, cfg::kFillLightDiffuse);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, cfg::kAmbientLight);

    // Specular highlights are added after texturing, so the diffuse texture
    // is not washed out by the highlight (OpenGL 1.2 separate specular).
    glLightModeli(GL_LIGHT_MODEL_COLOR_CONTROL, GL_SEPARATE_SPECULAR_COLOR);
    glMaterialfv(GL_FRONT, GL_SPECULAR, cfg::kMaterialSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, cfg::kMaterialShininess);

    // Textures modulate the lit surface colour. TextureManager::bind() sets
    // this again per texture, but setting it once makes the default explicit.
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);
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

    // FixedTimestep also rejects negative deltas and clamps stalls.
    const int steps = stepClock_.advance(frameDelta);
    for (int i = 0; i < steps; ++i) {
        updateSimulation(cfg::kSimDt);
    }

    // Camera movement is a view concern, not simulation state. It uses the
    // same clamped real delta so free-fly speed is frame-rate independent.
    const double cameraDt = std::max(0.0, std::min(frameDelta, cfg::kMaxFrameDelta));
    camera_.update(input_, cameraDt);
    input_.endFrame();

    glutPostRedisplay();
}

void App::updateSimulation(double dt) {
    sim_.timeSeconds += dt;
    const RobotEvent event =
        updateRobot(sim_.robot, grid_, static_cast<float>(dt));
    handleRobotEvent(event);
}

void App::initializeRobot() {
    initRobot(sim_.robot, 1, Int2{cfg::kRobotSpawnX, cfg::kRobotSpawnZ}, grid_);
    sim_.robot.heading = 0.0f;
    sim_.robot.targetHeading = 0.0f;

    std::printf("[robot] Phase 6: shuttle #%d ready at cell (%d,%d); "
                "SPACE dispatches a random occupied slot; lift %.2f-%.2f m\n",
                sim_.robot.id, sim_.robot.cell.x, sim_.robot.cell.z,
                cfg::kRobotLiftMin, cfg::kRobotLiftMax);
    std::fflush(stdout);
}

void App::dispatchRandomTask() {
    if (sim_.robot.state != RobotState::Idle) {
        std::printf("[task] robot #%d is busy (%s); wait for the current task\n",
                    sim_.robot.id, "active");
        std::fflush(stdout);
        return;
    }

    std::vector<std::pair<Int2, int>> candidates;
    for (const Int2& rack : grid_.rackCells()) {
        for (int level = cfg::kRobotMinPickLevel; level < grid_.levels(); ++level) {
            if (grid_.slot(rack.x, rack.z, level).occupied) {
                candidates.emplace_back(rack, level);
            }
        }
    }

    if (candidates.empty()) {
        std::printf("[task] no occupied pickable slot remains\n");
        std::fflush(stdout);
        return;
    }

    std::uniform_int_distribution<int> pick(
        0, static_cast<int>(candidates.size()) - 1);
    const auto [rackCell, level] = candidates[pick(rng_)];
    const Int2 access = grid_.accessCell(rackCell.x, rackCell.z);
    if (access.x < 0) {
        std::printf("[task] rack (%d,%d) has no access cell\n", rackCell.x, rackCell.z);
        std::fflush(stdout);
        return;
    }

    const int taskId = nextTaskId_++;
    const bool assigned = assignPickTask(
        sim_.robot, grid_, taskId, rackCell, level, access,
        Int2{cfg::kRobotBayAccessX, cfg::kRobotBayAccessZ},
        Int2{cfg::kRobotBayDropX, cfg::kRobotBayDropZ});
    if (!assigned) {
        std::printf("[task] #%d could not be assigned from cell (%d,%d)\n",
                    taskId, sim_.robot.cell.x, sim_.robot.cell.z);
    } else {
        std::printf("[task] #%d assigned: rack (%d,%d,L%d) via (%d,%d), "
                    "%zu path cells\n",
                    taskId, rackCell.x, rackCell.z, level, access.x, access.z,
                    sim_.robot.path.size());
    }
    std::fflush(stdout);
}

void App::handleRobotEvent(const RobotEvent& event) {
    switch (event.type) {
        case RobotEventType::None:
            break;

        case RobotEventType::Picked: {
            Slot& slot = grid_.slot(event.rackCell.x, event.rackCell.z,
                                    event.rackLevel);
            slot.occupied = false;
            std::printf("[task] #%d picked box variant %u at R(%d,%d,L%d); "
                        "rack slot now empty\n",
                        event.taskId, static_cast<unsigned>(event.variant),
                        event.rackCell.x, event.rackCell.z, event.rackLevel);
            std::fflush(stdout);
            break;
        }

        case RobotEventType::Dropped:
            sim_.bayDrops.push_back(BayDrop{event.bayCell, event.variant});
            while (sim_.bayDrops.size() >
                   static_cast<std::size_t>(cfg::kBayDropVisualLimit)) {
                sim_.bayDrops.erase(sim_.bayDrops.begin());
            }
            std::printf("[task] #%d DONE: box variant %u dropped at bay (%d,%d); "
                        "battery %.0f%%\n",
                        event.taskId, static_cast<unsigned>(event.variant),
                        event.bayCell.x, event.bayCell.z,
                        static_cast<double>(sim_.robot.battery) * 100.0);
            std::fflush(stdout);
            break;

        case RobotEventType::Failed:
            std::printf("[task] #%d FAILED for robot #%d at cell (%d,%d)\n",
                        event.taskId, event.robotId, sim_.robot.cell.x,
                        sim_.robot.cell.z);
            std::fflush(stdout);
            break;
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

    const bool activePath =
        !sim_.robot.path.empty() && sim_.robot.state != RobotState::Idle;
    if (!activePath && demoPath_.empty()) {
        return;
    }

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);  // additive glow on the dark floor
    glDepthMask(GL_FALSE);

    if (activePath) {
        drawPath(sim_.robot.path, sim_.robot.pathTurnPoints);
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

    // Opaque static geometry, inventory boxes and animated belts first; the
    // alpha-blended floor decals go last so depth testing hides them behind
    // racks and boxes.
    environment_.renderStatic();
    environment_.renderInventory(grid_, textures_);
    renderDroppedBoxes();
    environment_.renderAnimated(textures_, sim_.timeSeconds);
    environment_.renderDecals(grid_, textures_);
    renderPathOverlay();
    drawRobot(sim_.robot, textures_);
    renderDebugOverlay();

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
    std::snprintf(title, sizeof(title),
                  "%s | %.0f FPS | sim %.1f s | tick %llu | %s%s",
                  cfg::kWindowTitle,
                  fps_,
                  sim_.timeSeconds,
                  stepClock_.ticks(),
                  camera_.modeName(),
                  pathTag);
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
        case '4':
            setCameraMode(CameraMode::FreeFly);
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
        case ' ':
            dispatchRandomTask();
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
}

void App::onSpecialKeyUp(int key) {
    input_.onSpecialKeyUp(key);
}

void App::onMouse(int button, int state, int x, int y) {
    input_.onMouse(button, state, x, y);
}

void App::onMouseMotion(int x, int y) {
    input_.onMouseMotion(x, y);
}

void App::onMousePassiveMotion(int x, int y) {
    input_.onMousePassiveMotion(x, y);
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

void App::logSummary() const {
    const double wallSeconds = firstIdle_ ? 0.0 : nowSeconds() - startTime_;
    const double ratio = wallSeconds > 1e-6 ? sim_.timeSeconds / wallSeconds : 0.0;
    std::printf("[app] closed: wall %.2f s, sim %.2f s (%.2fx real time), %llu ticks, %d frames\n",
                wallSeconds, sim_.timeSeconds, ratio, stepClock_.ticks(), framesRendered_);
    std::fflush(stdout);
}
