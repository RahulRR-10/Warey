// render/camera.cpp
#include "render/camera.h"

#include "input.h"
#include "sim/robot.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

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

void Camera::applyView() const {
    applyLookAt(eye(), target(), up());
}

// ---------------------------------------------------------------------------
// 1: Overview orbit camera
// ---------------------------------------------------------------------------
OrbitCamera::OrbitCamera()
    : target_{cfg::kOverviewTarget[0], cfg::kOverviewTarget[1], cfg::kOverviewTarget[2]} {}

Vec3 OrbitCamera::eye() const {
    const float yaw = degToRad(yawDeg_);
    const float pitch = degToRad(pitchDeg_);
    const Vec3 offset{
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch),
        std::cos(pitch) * std::cos(yaw),
    };
    return target_ + offset * distance_;
}

void OrbitCamera::onMouseDrag(float dx, float dy) {
    yawDeg_ = wrapDegrees360(yawDeg_ - dx * cfg::kOverviewOrbitSensitivityDegPerPixel);
    pitchDeg_ = clampf(pitchDeg_ - dy * cfg::kOverviewOrbitSensitivityDegPerPixel,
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
// 2: Robot POV camera
// ---------------------------------------------------------------------------
void RobotPovCamera::updateRobot(const Robot& robot, double dt) {
    const float forwardX = std::sin(robot.heading);
    const float forwardZ = std::cos(robot.heading);
    const Vec3 forward{forwardX, 0.0f, forwardZ};

    const float liftOffset = std::max(0.0f, robot.liftHeight - cfg::kRobotLiftMin);
    bobPhase_ = std::fmod(bobPhase_ + static_cast<float>(dt) * cfg::kRobotPovBobFrequency, 2.0f * kPi);
    const float speedRatio = clampf(robot.speed / cfg::kRobotMaxSpeed, 0.0f, 1.0f);
    const float bob = std::sin(bobPhase_) * cfg::kRobotPovBobAmplitude * speedRatio;

    eye_ = robot.pos + Vec3{0.0f, cfg::kRobotPovEyeY + liftOffset * cfg::kRobotPovLiftEyeRatio + bob, 0.0f}
           + forward * cfg::kRobotPovEyeZ;
    target_ = eye_ + forward * 5.0f - Vec3{0.0f, liftOffset * cfg::kRobotPovRackTiltRatio, 0.0f};
}

void RobotPovCamera::onActivate() {
    bobPhase_ = 0.0f;
}

// ---------------------------------------------------------------------------
// 3: Chase camera
// ---------------------------------------------------------------------------
ChaseCamera::ChaseCamera() = default;

void ChaseCamera::updateRobot(const Robot& robot, double dt) {
    const float yaw = robot.heading + degToRad(yawOffsetDeg_);
    const float forwardX = std::sin(yaw);
    const float forwardZ = std::cos(yaw);
    const Vec3 forward{forwardX, 0.0f, forwardZ};

    const Vec3 idealTarget = robot.pos + Vec3{0.0f, cfg::kChaseCameraTargetLift, 0.0f} + forward * 0.8f;
    const Vec3 idealEye = robot.pos + Vec3{0.0f, height_, 0.0f} - forward * distance_;

    if (!initialized_) {
        eye_ = idealEye;
        target_ = idealTarget;
        initialized_ = true;
    } else {
        const float alpha = 1.0f - std::exp(-cfg::kChaseCameraSpringRate * static_cast<float>(dt));
        eye_ = lerp(eye_, idealEye, alpha);
        target_ = lerp(target_, idealTarget, alpha);
    }
}

void ChaseCamera::onWheel(int direction) {
    if (direction == 0) return;
    const float step = (direction > 0) ? -0.4f : 0.4f;
    distance_ = clampf(distance_ + step, cfg::kChaseCameraMinDistance, cfg::kChaseCameraMaxDistance);
}

void ChaseCamera::onMouseDrag(float dx, float /*dy*/) {
    yawOffsetDeg_ = wrapDegrees360(yawOffsetDeg_ + dx * 0.35f);
}

void ChaseCamera::onActivate() {
    initialized_ = false; // snap on mode switch
}

// ---------------------------------------------------------------------------
// 4: Free-fly camera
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

void FreeFlyCamera::onMouseDrag(float dx, float dy) {
    yawDeg_ = wrapDegrees360(yawDeg_ + dx * cfg::kFreeFlyLookSensitivityDegPerPixel);
    pitchDeg_ = clampf(pitchDeg_ - dy * cfg::kFreeFlyLookSensitivityDegPerPixel,
                       cfg::kFreeFlyMinPitchDeg,
                       cfg::kFreeFlyMaxPitchDeg);
}

void FreeFlyCamera::update(const InputState& input, double dt) {
    const Vec3 forward = forwardDirection();
    const Vec3 right = normalize(cross(forward, Vec3{0.0f, 1.0f, 0.0f}));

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
// 5: Cinematic flythrough camera
// ---------------------------------------------------------------------------
FlythroughCamera::FlythroughCamera() {
    evaluateSpline();
}

void FlythroughCamera::onActivate() {
    u_ = 0.0f;
    evaluateSpline();
}

void FlythroughCamera::evaluateSpline() {
    const int N = cfg::kFlythroughWaypointCount;
    const int i1 = static_cast<int>(u_) % N;
    const float t = u_ - static_cast<float>(static_cast<int>(u_));

    const int i0 = (i1 + N - 1) % N;
    const int i2 = (i1 + 1) % N;
    const int i3 = (i1 + 2) % N;

    auto makeVec = [](int idx, int offset) -> Vec3 {
        return Vec3{
            cfg::kFlythroughWaypoints[idx][offset + 0],
            cfg::kFlythroughWaypoints[idx][offset + 1],
            cfg::kFlythroughWaypoints[idx][offset + 2],
        };
    };

    const Vec3 p0_eye = makeVec(i0, 0);
    const Vec3 p1_eye = makeVec(i1, 0);
    const Vec3 p2_eye = makeVec(i2, 0);
    const Vec3 p3_eye = makeVec(i3, 0);
    eye_ = catmullRom(p0_eye, p1_eye, p2_eye, p3_eye, t);

    const Vec3 p0_tgt = makeVec(i0, 3);
    const Vec3 p1_tgt = makeVec(i1, 3);
    const Vec3 p2_tgt = makeVec(i2, 3);
    const Vec3 p3_tgt = makeVec(i3, 3);
    target_ = catmullRom(p0_tgt, p1_tgt, p2_tgt, p3_tgt, t);
}

void FlythroughCamera::update(const InputState& /*input*/, double dt) {
    const float N = static_cast<float>(cfg::kFlythroughWaypointCount);
    u_ = std::fmod(u_ + static_cast<float>(dt) * cfg::kFlythroughSpeed, N);
    evaluateSpline();
}

// ---------------------------------------------------------------------------
// CameraController
// ---------------------------------------------------------------------------
CameraController::CameraController() {
    dock_.setCenter({44.0f, 2.2f, 8.25f});
    dock_.setDistance(18.0f);
    dock_.setYawDeg(220.0f);
    dock_.setPitchDeg(22.0f);

    currentEye_ = overview_.eye();
    currentTarget_ = overview_.target();
}

void CameraController::startTransition(const Vec3& fromEye, const Vec3& fromTarget) {
    transitionStartEye_ = fromEye;
    transitionStartTarget_ = fromTarget;
    transitionTimer_ = 0.0f;
    transitionDuration_ = cfg::kCameraTransitionDuration;
    transitionActive_ = true;
}

void CameraController::apply(int viewportWidth, int viewportHeight) const {
    const int width = std::max(1, viewportWidth);
    const int height = std::max(1, viewportHeight);

    glViewport(0, 0, width, height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    const double aspect = static_cast<double>(width) / static_cast<double>(height);
    const double nearZ = static_cast<double>(cfg::kCameraNearPlane);
    const double top = nearZ * std::tan(static_cast<double>(degToRad(cfg::kCameraFovYDeg)) * 0.5);
    const double right = top * aspect;
    glFrustum(-right, right, -top, top, nearZ, static_cast<double>(cfg::kCameraFarPlane));

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    if (transitionActive_) {
        applyLookAt(currentEye_, currentTarget_, Vec3{0.0f, 1.0f, 0.0f});
    } else {
        active().applyView();
    }
}

void CameraController::update(const InputState& input, double dt, const std::vector<Robot>& robots) {
    if (!robots.empty()) {
        selectedRobotIndex_ = std::max(0, std::min(selectedRobotIndex_, static_cast<int>(robots.size()) - 1));
        const Robot& selectedRobot = robots[selectedRobotIndex_];
        pov_.updateRobot(selectedRobot, dt);
        chase_.updateRobot(selectedRobot, dt);
    }

    Camera& cam = active();

    const float dx = input.mouseDeltaX();
    const float dy = input.mouseDeltaY();
    if (dx != 0.0f || dy != 0.0f) {
        cam.onMouseDrag(dx, dy);
    }

    int wheel = input.wheelDelta();
    while (wheel > 0) {
        cam.onWheel(1);
        --wheel;
    }
    while (wheel < 0) {
        cam.onWheel(-1);
        ++wheel;
    }

    cam.update(input, dt);

    if (transitionActive_) {
        transitionTimer_ += static_cast<float>(dt);
        const float s = smoothStep(transitionTimer_ / transitionDuration_);
        currentEye_ = lerp(transitionStartEye_, active().eye(), s);
        currentTarget_ = lerp(transitionStartTarget_, active().target(), s);

        if (transitionTimer_ >= transitionDuration_) {
            transitionActive_ = false;
            currentEye_ = active().eye();
            currentTarget_ = active().target();
        }
    } else {
        currentEye_ = active().eye();
        currentTarget_ = active().target();
    }
}

void CameraController::setMode(CameraMode mode) {
    if (mode_ == mode) {
        return;
    }
    startTransition(currentEye_, currentTarget_);
    mode_ = mode;
    active().onActivate();
}

void CameraController::cycleSelectedRobot(bool reverse, int robotCount) {
    if (robotCount <= 0) return;
    const int oldIndex = selectedRobotIndex_;
    selectedRobotIndex_ = reverse ? (selectedRobotIndex_ + robotCount - 1) % robotCount
                                  : (selectedRobotIndex_ + 1) % robotCount;

    if (mode_ == CameraMode::RobotPOV || mode_ == CameraMode::Chase) {
        startTransition(currentEye_, currentTarget_);
    }

    std::printf("[fleet] selected robot #%d (was #%d)\n", selectedRobotIndex_ + 1, oldIndex + 1);
    std::fflush(stdout);
}

void CameraController::setSelectedRobotIndex(int index, int robotCount) {
    if (robotCount <= 0) return;
    index = std::max(0, std::min(index, robotCount - 1));
    if (index != selectedRobotIndex_) {
        if (mode_ == CameraMode::RobotPOV || mode_ == CameraMode::Chase) {
            startTransition(currentEye_, currentTarget_);
        }
        selectedRobotIndex_ = index;
    }
}

const char* CameraController::modeName() const {
    switch (mode_) {
        case CameraMode::Overview:   return "Overview (1)";
        case CameraMode::RobotPOV:   return "Robot POV (2)";
        case CameraMode::Chase:      return "Chase Cam (3)";
        case CameraMode::FreeFly:    return "Free-fly (4)";
        case CameraMode::Flythrough: return "Flythrough (5)";
        case CameraMode::DockView:   return "Loading Dock & Truck (6)";
    }
    return "Unknown";
}

Camera& CameraController::active() {
    switch (mode_) {
        case CameraMode::Overview:   return overview_;
        case CameraMode::RobotPOV:   return pov_;
        case CameraMode::Chase:      return chase_;
        case CameraMode::FreeFly:    return freeFly_;
        case CameraMode::Flythrough: return flythrough_;
        case CameraMode::DockView:   return dock_;
    }
    return overview_;
}

const Camera& CameraController::active() const {
    switch (mode_) {
        case CameraMode::Overview:   return overview_;
        case CameraMode::RobotPOV:   return pov_;
        case CameraMode::Chase:      return chase_;
        case CameraMode::FreeFly:    return freeFly_;
        case CameraMode::Flythrough: return flythrough_;
        case CameraMode::DockView:   return dock_;
    }
    return overview_;
}
