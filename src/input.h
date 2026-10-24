// input.h
// Keyboard/mouse state collection, separate from camera and simulation logic.
//
// GLUT delivers input through callbacks. InputState remembers which keys and
// buttons are held and accumulates mouse/wheel deltas for the next frame.
// App forwards events here; CameraController consumes the state.
#pragma once

#include <array>

class InputState {
public:
    void onKeyDown(unsigned char key, bool shiftModifier);
    void onKeyUp(unsigned char key, bool shiftModifier);
    void onSpecialKeyDown(int key);
    void onSpecialKeyUp(int key);

    void onMouse(int button, int state, int x, int y);
    void onMouseMotion(int x, int y);
    void onMousePassiveMotion(int x, int y);
    void onMouseWheel(int direction);

    // Clears per-frame deltas. Call after the camera has consumed them.
    void endFrame();

    bool isKeyDown(unsigned char key) const;
    bool shiftDown() const { return shiftDown_; }
    bool leftMouseDown() const { return leftMouseDown_; }
    bool rightMouseDown() const { return rightMouseDown_; }

    float mouseDeltaX() const { return mouseDeltaX_; }
    float mouseDeltaY() const { return mouseDeltaY_; }
    int wheelDelta() const { return wheelDelta_; }

    int mouseX() const { return mouseX_; }
    int mouseY() const { return mouseY_; }

private:
    static unsigned char normalizeKey(unsigned char key);

    std::array<bool, 256> keys_{};
    bool shiftDown_ = false;
    bool leftMouseDown_ = false;
    bool rightMouseDown_ = false;

    bool haveMousePosition_ = false;
    int mouseX_ = 0;
    int mouseY_ = 0;
    int lastMouseX_ = 0;
    int lastMouseY_ = 0;

    float mouseDeltaX_ = 0.0f;
    float mouseDeltaY_ = 0.0f;
    int wheelDelta_ = 0;
};
