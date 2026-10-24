// input.cpp
#include "input.h"

#include <GL/freeglut.h>

unsigned char InputState::normalizeKey(unsigned char key) {
    // Treat 'W' and 'w' as the same physical key.
    if (key >= 'A' && key <= 'Z') {
        return static_cast<unsigned char>(key - 'A' + 'a');
    }
    return key;
}

void InputState::onKeyDown(unsigned char key, bool shiftModifier) {
    keys_[normalizeKey(key)] = true;
    shiftDown_ = shiftModifier;
}

void InputState::onKeyUp(unsigned char key, bool shiftModifier) {
    keys_[normalizeKey(key)] = false;
    shiftDown_ = shiftModifier;
}

void InputState::onSpecialKeyDown(int key) {
    // freeglut reports modifier keys as special keys; use them to keep the
    // shift state correct even when shift is pressed/released on its own.
    if (key == GLUT_KEY_SHIFT_L || key == GLUT_KEY_SHIFT_R) {
        shiftDown_ = true;
    }
}

void InputState::onSpecialKeyUp(int key) {
    if (key == GLUT_KEY_SHIFT_L || key == GLUT_KEY_SHIFT_R) {
        shiftDown_ = false;
    }
}

void InputState::onMouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        leftMouseDown_ = (state == GLUT_DOWN);
        if (leftMouseDown_) {
            lastMouseX_ = x;
            lastMouseY_ = y;
            haveMousePosition_ = true;
            mouseDeltaX_ = 0.0f;
            mouseDeltaY_ = 0.0f;
        }
    } else if (button == GLUT_RIGHT_BUTTON) {
        rightMouseDown_ = (state == GLUT_DOWN);
    }

    mouseX_ = x;
    mouseY_ = y;
}

void InputState::onMouseMotion(int x, int y) {
    if (leftMouseDown_ && haveMousePosition_) {
        mouseDeltaX_ += static_cast<float>(x - lastMouseX_);
        mouseDeltaY_ += static_cast<float>(y - lastMouseY_);
    }

    lastMouseX_ = x;
    lastMouseY_ = y;
    haveMousePosition_ = true;
    mouseX_ = x;
    mouseY_ = y;
}

void InputState::onMousePassiveMotion(int x, int y) {
    // Passive motion does not look/orbit; the controls use left-drag. Keep
    // the last position so the first drag does not produce a jump.
    lastMouseX_ = x;
    lastMouseY_ = y;
    haveMousePosition_ = true;
    mouseX_ = x;
    mouseY_ = y;
}

void InputState::onMouseWheel(int direction) {
    wheelDelta_ += direction;
}

void InputState::endFrame() {
    mouseDeltaX_ = 0.0f;
    mouseDeltaY_ = 0.0f;
    wheelDelta_ = 0;
}

bool InputState::isKeyDown(unsigned char key) const {
    return keys_[normalizeKey(key)];
}
