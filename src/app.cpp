// app.cpp
// Phase 0 implementation: window state, fixed-timestep loop and a rotating
// test cube. No warehouse simulation exists yet.
#include "app.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#ifdef _WIN32
#include <windows.h>
#endif

#include "math_utils.h"

// Windows' <GL/gl.h> only declares OpenGL 1.1 constants. These two are core
// OpenGL 1.3 (multisampling), so define them locally instead of adding GLEW
// just for constants.
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif
#ifndef GL_SAMPLES
#define GL_SAMPLES 0x80A9
#endif
#ifndef GL_SAMPLE_BUFFERS
#define GL_SAMPLE_BUFFERS 0x80A8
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

// Draws an axis-aligned cube centred on the origin. Winding is CCW when seen
// from outside so back-face culling works. Normals are per face, which is
// exactly what a box needs; Phase 2 replaces this with the textured version.
void drawTestCube(float size) {
    static const float vertices[6][4][3] = {
        // +X
        {{+0.5f, -0.5f, +0.5f}, {+0.5f, -0.5f, -0.5f}, {+0.5f, +0.5f, -0.5f}, {+0.5f, +0.5f, +0.5f}},
        // -X
        {{-0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, +0.5f}, {-0.5f, +0.5f, +0.5f}, {-0.5f, +0.5f, -0.5f}},
        // +Y
        {{-0.5f, +0.5f, +0.5f}, {+0.5f, +0.5f, +0.5f}, {+0.5f, +0.5f, -0.5f}, {-0.5f, +0.5f, -0.5f}},
        // -Y
        {{-0.5f, -0.5f, -0.5f}, {+0.5f, -0.5f, -0.5f}, {+0.5f, -0.5f, +0.5f}, {-0.5f, -0.5f, +0.5f}},
        // +Z
        {{-0.5f, -0.5f, +0.5f}, {+0.5f, -0.5f, +0.5f}, {+0.5f, +0.5f, +0.5f}, {-0.5f, +0.5f, +0.5f}},
        // -Z
        {{+0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f}, {-0.5f, +0.5f, -0.5f}, {+0.5f, +0.5f, -0.5f}},
    };
    static const float normals[6][3] = {
        {+1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f},
        {0.0f, +1.0f, 0.0f}, {0.0f, -1.0f, 0.0f},
        {0.0f, 0.0f, +1.0f}, {0.0f, 0.0f, -1.0f},
    };

    glBegin(GL_QUADS);
    for (int face = 0; face < 6; ++face) {
        glNormal3fv(normals[face]);
        glColor3fv(cfg::kCubeFaceColors[face]);
        for (int vertex = 0; vertex < 4; ++vertex) {
            glVertex3f(vertices[face][vertex][0] * size,
                       vertices[face][vertex][1] * size,
                       vertices[face][vertex][2] * size);
        }
    }
    glEnd();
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
    std::printf("[init] Camera         : %s (1 = overview, 4 = free-fly, D = debug grid)\n",
                camera_.modeName());
    std::fflush(stdout);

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

    // Temporary test-scene lighting. Phase 9 replaces this with LightManager
    // (camera-relative light setup, headlights, beacons, emergency mode).
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glLightfv(GL_LIGHT0, GL_POSITION, cfg::kKeyLightPosition);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, cfg::kKeyLightDiffuse);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, cfg::kAmbientLight);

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
    sim_.cubeAngleDeg += static_cast<float>(cfg::kCubeRotationDegPerSec * dt);
    if (sim_.cubeAngleDeg >= 360.0f) {
        sim_.cubeAngleDeg = std::fmod(sim_.cubeAngleDeg, 360.0f);
    }
}

void App::onDisplay() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    // Camera::apply() sets viewport, projection and view for this frame.
    camera_.apply(viewportWidth_, viewportHeight_);
    renderDebugOverlay();

    glPushMatrix();
    glTranslatef(0.0f, cfg::kCubeSize * 0.5f, 0.0f);
    glRotatef(sim_.cubeAngleDeg, 0.0f, 1.0f, 0.0f);
    drawTestCube(cfg::kCubeSize);
    glPopMatrix();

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
    std::snprintf(title, sizeof(title),
                  "%s | %.0f FPS | sim %.1f s | tick %llu | %s",
                  cfg::kWindowTitle,
                  fps_,
                  sim_.timeSeconds,
                  stepClock_.ticks(),
                  camera_.modeName());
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

    const float halfWidth = 0.5f * static_cast<float>(cfg::kGridWidth) * cfg::kCellSize;
    const float halfHeight = 0.5f * static_cast<float>(cfg::kGridHeight) * cfg::kCellSize;

    glDisable(GL_LIGHTING);

    glLineWidth(cfg::kDebugGridLineWidth);
    glColor3fv(cfg::kDebugGridColor);
    glBegin(GL_LINES);
    for (int i = 0; i <= cfg::kGridWidth; ++i) {
        const float x = -halfWidth + static_cast<float>(i) * cfg::kCellSize;
        glVertex3f(x, cfg::kDebugGridY, -halfHeight);
        glVertex3f(x, cfg::kDebugGridY, halfHeight);
    }
    for (int j = 0; j <= cfg::kGridHeight; ++j) {
        const float z = -halfHeight + static_cast<float>(j) * cfg::kCellSize;
        glVertex3f(-halfWidth, cfg::kDebugGridY, z);
        glVertex3f(halfWidth, cfg::kDebugGridY, z);
    }
    glEnd();

    // World axes: X red, Y green, Z blue.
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
