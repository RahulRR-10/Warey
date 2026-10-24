// render/camera.cpp
#include "render/camera.h"

#include "input.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>

namespace {

// Equivalent to gluLookAt, kept local so the project does not need GLU.
void applyLookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
    const Vec3 forward = normalize(target - eye);
    const Vec3 side = normalize(cross(forward, up));
    const Vec3 cameraUp = cross(side, forward);

    const float matrix[16] = {
        side.x, cameraUp.x, -forward.x, 0.0f,
        side.y, cameraUp.y, -forward.y, 0.0f,
        side.z, cameraUp.z, -forward.z, 0.0f,
        -dot(side, eye), -dot(cameraUp, eye), dot(forward, eye), 1.0f,
    };
    glMultMatrixf(matrix);
}

float wrapDegrees360(float degrees) {
    degrees = std::fmod(degrees, 360.0f);
    if (degrees < 0.0f) {
        degrees += 360.0f;
    }
    return degrees;
}

}  // namespace

// ---------------------------------------------------------------------------
// Camera base class
// ---------------------------------------------------------------------------
void Camera::apply(int viewportWidth, int viewportHeight) const {
    const int width = std::max(1, viewportWidth);
    const int height = std::max(1, viewportHeight);

    glViewport(0, 0, width, height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    const double aspect = static_cast<double>(width) / static_cast<double>(height);
    const double nearZ = static_cast<double>(nearPlane_);
    const double top = nearZ * std::tan(static_cast<double>(degToRad(fovYDeg_)) * 0.5);
    const double right = top * aspect;
    glFrustum(-right, right, -top, top, nearZ, static_cast<double>(farPlane_));

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    applyView();
}

// ---------------------------------------------------------------------------
// Overview orbit camera
// ---------------------------------------------------------------------------
OrbitCamera::OrbitCamera()
    : target_{cfg::kOverviewTarget[0], cfg::kOverviewTarget[1], cfg::kOverviewTarget[2]} {}

void OrbitCamera::applyView() const {
    const float yaw = degToRad(yawDeg_);
    const float pitch = degToRad(pitchDeg_);
    const Vec3 offset{
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch),
        std::cos(pitch) * std::cos(yaw),
    };
    const Vec3 eye = target_ + offset * distance_;
    applyLookAt(eye, target_, Vec3{0.0f, 1.0f, 0.0f});
}

void OrbitCamera::onMouseDrag(float dx, float dy) {
    // Dragging right orbits around the target; dragging up raises the eye.
    yawDeg_ = wrapDegrees360(
        yawDeg_ - dx * cfg::kOverviewOrbitSensitivityDegPerPixel);
    pitchDeg_ = clampf(
        pitchDeg_ - dy * cfg::kOverviewOrbitSensitivityDegPerPixel,
        cfg::kOverviewMinPitchDeg,
        cfg::kOverviewMaxPitchDeg);
}

void OrbitCamera::onWheel(int direction) {
    if (direction == 0) {
        return;
    }
    const float factor = (direction > 0)
        ? (1.0f / cfg::kOverviewZoomFactor)
        : cfg::kOverviewZoomFactor;
    distance_ = clampf(distance_ * factor,
                       cfg::kOverviewMinDistance,
                       cfg::kOverviewMaxDistance);
}

// ---------------------------------------------------------------------------
// Free-fly camera
// ---------------------------------------------------------------------------
FreeFlyCamera::FreeFlyCamera()
    : position_{cfg::kFreeFlyStartPosition[0],
                cfg::kFreeFlyStartPosition[1],
                cfg::kFreeFlyStartPosition[2]} {}

Vec3 FreeFlyCamera::forwardDirection() const {
    const float yaw = degToRad(yawDeg_);
    const float pitch = degToRad(pitchDeg_);
    return normalize(Vec3{
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch),
        std::cos(pitch) * std::cos(yaw),
    });
}

void FreeFlyCamera::applyView() const {
    applyLookAt(position_,
                position_ + forwardDirection(),
                Vec3{0.0f, 1.0f, 0.0f});
}

void FreeFlyCamera::onMouseDrag(float dx, float dy) {
    yawDeg_ = wrapDegrees360(
        yawDeg_ + dx * cfg::kFreeFlyLookSensitivityDegPerPixel);
    pitchDeg_ = clampf(
        pitchDeg_ - dy * cfg::kFreeFlyLookSensitivityDegPerPixel,
        cfg::kFreeFlyMinPitchDeg,
        cfg::kFreeFlyMaxPitchDeg);
}

void FreeFlyCamera::update(const InputState& input, double dt) {
    const Vec3 forward = forwardDirection();
    const Vec3 right = normalize(cross(Vec3{0.0f, 1.0f, 0.0f}, forward));

    Vec3 movement{};
    if (input.isKeyDown('w')) movement += forward;
    if (input.isKeyDown('s')) movement -= forward;
    if (input.isKeyDown('d')) movement += right;
    if (input.isKeyDown('a')) movement -= right;
    if (input.isKeyDown('e')) movement.y += 1.0f;
    if (input.isKeyDown('q')) movement.y -= 1.0f;

    if (lengthSquared(movement) <= 0.0f) {
        return;
    }

    const float speed = cfg::kFreeFlySpeed *
        (input.shiftDown() ? cfg::kFreeFlyFastMultiplier : 1.0f);
    movement = normalize(movement) * (speed * static_cast<float>(dt));
    position_ += movement;
    position_.y = std::max(position_.y, cfg::kFreeFlyMinHeight);
}

// ---------------------------------------------------------------------------
// Camera selection
// ---------------------------------------------------------------------------
void CameraController::apply(int viewportWidth, int viewportHeight) const {
    active().apply(viewportWidth, viewportHeight);
}

void CameraController::update(const InputState& input, double dt) {
    Camera& camera = active();

    const float dx = input.mouseDeltaX();
    const float dy = input.mouseDeltaY();
    if (dx != 0.0f || dy != 0.0f) {
        camera.onMouseDrag(dx, dy);
    }

    int wheel = input.wheelDelta();
    while (wheel > 0) {
        camera.onWheel(1);
        --wheel;
    }
    while (wheel < 0) {
        camera.onWheel(-1);
        ++wheel;
    }

    camera.update(input, dt);
}

void CameraController::setMode(CameraMode mode) {
    if (mode_ == mode) {
        return;
    }
    mode_ = mode;
    active().onActivate();
}

const char* CameraController::modeName() const {
    return (mode_ == CameraMode::Overview) ? "Overview" : "Free-fly";
}

Camera& CameraController::active() {
    return (mode_ == CameraMode::Overview)
        ? static_cast<Camera&>(overview_)
        : static_cast<Camera&>(freeFly_);
}

const Camera& CameraController::active() const {
    return (mode_ == CameraMode::Overview)
        ? static_cast<const Camera&>(overview_)
        : static_cast<const Camera&>(freeFly_);
}
