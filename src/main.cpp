// main.cpp
// GLUT setup and callbacks only. All application logic lives in App.
#include <GL/freeglut.h>

#if defined(_WIN32)
// Request high-performance dedicated GPU on dual-GPU laptops (NVIDIA Optimus / AMD PowerXpress)
extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "app.h"
#include "config.h"

namespace {

std::unique_ptr<App> g_app;

void onDisplay() {
    if (g_app) {
        g_app->onDisplay();
    }
}

void onIdle() {
    if (g_app) {
        g_app->onIdle();
    }
}

void onReshape(int width, int height) {
    if (g_app) {
        g_app->onReshape(width, height);
    }
}

void onKeyboard(unsigned char key, int /*x*/, int /*y*/) {
    if (g_app) {
        g_app->onKeyboard(key);
    }
}

void onKeyboardUp(unsigned char key, int /*x*/, int /*y*/) {
    if (g_app) {
        g_app->onKeyboardUp(key);
    }
}

void onSpecialKeyDown(int key, int /*x*/, int /*y*/) {
    if (g_app) {
        g_app->onSpecialKeyDown(key);
    }
}

void onSpecialKeyUp(int key, int /*x*/, int /*y*/) {
    if (g_app) {
        g_app->onSpecialKeyUp(key);
    }
}

void onMouse(int button, int state, int x, int y) {
    if (g_app) {
        g_app->onMouse(button, state, x, y);
    }
}

void onMouseMotion(int x, int y) {
    if (g_app) {
        g_app->onMouseMotion(x, y);
    }
}

void onMousePassiveMotion(int x, int y) {
    if (g_app) {
        g_app->onMousePassiveMotion(x, y);
    }
}

void onMouseWheel(int wheel, int direction, int x, int y) {
    (void)wheel;
    (void)x;
    (void)y;
    if (g_app) {
        g_app->onMouseWheel(direction);
    }
}

void onClose() {
    if (g_app) {
        g_app->requestExit();
    }
}

void printUsage(const char* executable) {
    std::printf("Usage: %s [options]\n", executable);
    std::printf("  --robots N   set initial fleet size (1..20, default 4)\n");
    std::printf("  --frames N   render N frames then exit (automated smoke test)\n");
    std::printf("  --stress     run 12 robots at 2 orders/s for 300 s, then exit\n");
    std::printf("  --stress-seconds N  override the stress run duration\n");
    std::printf("  -h, --help   show this help\n");
    std::printf("\nControls:\n");
    std::printf("  1 / 4        overview / free-fly camera\n");
    std::printf("  left-drag    orbit (overview) or look (free-fly)\n");
    std::printf("  wheel        zoom (overview)\n");
    std::printf("  W A S D Q E  free-fly movement (Shift = fast)\n");
    std::printf("  G            toggle debug grid and world axes\n");
    std::printf("  V            toggle traffic heatmap\n");
    std::printf("  T            toggle A* path overlay\n");
    std::printf("  SPACE        queue a manual order for a random occupied slot\n");
    std::printf("  O            toggle automatic order generation\n");
    std::printf("  ESC          quit\n");
}

struct Options {
    int frameLimit = 0;
    int robots = 0;
    bool stress = false;
    int stressSeconds = cfg::kStressDurationSeconds;
    bool showHelp = false;
};

bool parsePositiveInt(const char* text, int& value) {
    if (text == nullptr || *text == '\0') {
        return false;
    }
    char* end = nullptr;
    const long parsed = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || parsed < 0 || parsed > 100000000L) {
        return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

bool parseOptions(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        if (std::strcmp(arg, "-h") == 0 || std::strcmp(arg, "--help") == 0) {
            options.showHelp = true;
        } else if (std::strcmp(arg, "--robots") == 0) {
            if (i + 1 >= argc || !parsePositiveInt(argv[++i], options.robots)) {
                std::fprintf(stderr, "--robots expects a positive integer (1..20)\n");
                return false;
            }
        } else if (std::strncmp(arg, "--robots=", 9) == 0) {
            if (!parsePositiveInt(arg + 9, options.robots)) {
                std::fprintf(stderr, "--robots expects a positive integer (1..20)\n");
                return false;
            }
        } else if (std::strcmp(arg, "--frames") == 0) {
            if (i + 1 >= argc || !parsePositiveInt(argv[++i], options.frameLimit)) {
                std::fprintf(stderr, "--frames expects a non-negative integer\n");
                return false;
            }
        } else if (std::strncmp(arg, "--frames=", 9) == 0) {
            if (!parsePositiveInt(arg + 9, options.frameLimit)) {
                std::fprintf(stderr, "--frames expects a non-negative integer\n");
                return false;
            }
        } else if (std::strcmp(arg, "--stress") == 0) {
            options.stress = true;
        } else if (std::strcmp(arg, "--stress-seconds") == 0) {
            if (i + 1 >= argc ||
                !parsePositiveInt(argv[++i], options.stressSeconds)) {
                std::fprintf(stderr,
                             "--stress-seconds expects a positive integer\n");
                return false;
            }
            options.stress = true;
        } else if (std::strncmp(arg, "--stress-seconds=", 17) == 0) {
            if (!parsePositiveInt(arg + 17, options.stressSeconds)) {
                std::fprintf(stderr,
                             "--stress-seconds expects a positive integer\n");
                return false;
            }
            options.stress = true;
        } else {
            std::fprintf(stderr, "Unknown option: %s\n", arg);
            return false;
        }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parseOptions(argc, argv, options)) {
        printUsage(argv[0]);
        return 2;
    }
    if (options.showHelp) {
        printUsage(argv[0]);
        return 0;
    }

    glutInit(&argc, argv);

    // Stencil is requested now because Phase 14 uses it for planar shadows,
    // and a GLUT window cannot add buffers after creation. Multisampling is a
    // request: software/remote drivers may return fewer samples (or none).
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH |
                        GLUT_STENCIL | GLUT_MULTISAMPLE);
    glutInitContextVersion(2, 1);
    glutInitContextProfile(GLUT_COMPATIBILITY_PROFILE);
    glutInitWindowSize(cfg::kWindowWidth, cfg::kWindowHeight);
    glutInitWindowPosition(cfg::kWindowPosX, cfg::kWindowPosY);

    if (glutCreateWindow(cfg::kWindowTitle) == 0) {
        std::fprintf(stderr, "Failed to create an OpenGL/GLUT window.\n");
        return 1;
    }

    // Make closing the window return from glutMainLoop so main() can clean up
    // instead of terminating the process from inside freeglut.
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);

    g_app = std::make_unique<App>();
    g_app->setFrameLimit(options.frameLimit);
    if (options.robots > 0) {
        g_app->setInitialRobotCount(options.robots);
    }
    g_app->setStressMode(options.stress, options.stressSeconds);
    g_app->onInit();

    glutDisplayFunc(onDisplay);
    glutIdleFunc(onIdle);
    glutReshapeFunc(onReshape);
    glutKeyboardFunc(onKeyboard);
    glutKeyboardUpFunc(onKeyboardUp);
    glutSpecialFunc(onSpecialKeyDown);
    glutSpecialUpFunc(onSpecialKeyUp);
    glutMouseFunc(onMouse);
    glutMotionFunc(onMouseMotion);
    glutPassiveMotionFunc(onMousePassiveMotion);
    glutMouseWheelFunc(onMouseWheel);
    glutIgnoreKeyRepeat(1);
    glutCloseFunc(onClose);

    glutMainLoop();

    // freeglut has already released its window/context state when the main
    // loop returns (GLUT_ACTION_GLUTMAINLOOP_RETURNS); do not call
    // glutDestroyWindow here.
    g_app->logSummary();
    g_app.reset();
    return 0;
}
