// render/camera.h
// Phase 10 camera system:
// 1 = Factory overview (orbit)
// 2 = Robot POV (eyes at front of platform, lifts with forks, speed head-bob)
// 3 = Chase camera (damped spring follow)
// 4 = Free-fly camera (WASD/QE + mouse look)
// 5 = Cinematic flythrough (Catmull-Rom spline loop)
#pragma once

#include <vector>

#include "config.h"
#include "math_utils.h"

class InputState;
struct Robot;

// ---------------------------------------------------------------------------
// Camera base class
// ---------------------------------------------------------------------------
class Camera {
public:
    Camera() = default;
    virtual ~Camera() = default;

    // Sets viewport, projection and view matrices for the current frame.
    void apply(int viewportWidth, int viewportHeight) const;

    virtual void update(const InputState& /*input*/, double /*dt*/) {}
    virtual void onMouseDrag(float /*dx*/, float /*dy*/) {}
    virtual void onWheel(int /*direction*/) {}
    virtual void onActivate() {}

    virtual Vec3 eye() const = 0;
    virtual Vec3 target() const = 0;
    virtual Vec3 up() const { return Vec3{0.0f, 1.0f, 0.0f}; }

    virtual void applyView() const;

protected:
    float fovYDeg_ = cfg::kCameraFovYDeg;
    float nearPlane_ = cfg::kCameraNearPlane;
    float farPlane_ = cfg::kCameraFarPlane;
};

// ---------------------------------------------------------------------------
// 1: Overview orbit camera
// ---------------------------------------------------------------------------
class OrbitCamera : public Camera {
public:
    OrbitCamera();

    void onMouseDrag(float dx, float dy) override;
    void onWheel(int direction) override;

    Vec3 eye() const override;
    Vec3 target() const override { return target_; }
    float distance() const { return distance_; }
    float yawDeg() const { return yawDeg_; }
    float pitchDeg() const { return pitchDeg_; }

    void setTarget(const Vec3& target) { target_ = target; }
    void setCenter(const Vec3& center) { target_ = center; }
    void setDistance(float distance) { distance_ = distance; }
    void setYawDeg(float yaw) { yawDeg_ = yaw; }
    void setPitchDeg(float pitch) { pitchDeg_ = pitch; }

private:
    Vec3 target_;
    float yawDeg_ = cfg::kOverviewStartYawDeg;
    float pitchDeg_ = cfg::kOverviewStartPitchDeg;
    float distance_ = cfg::kOverviewStartDistance;
};

// ---------------------------------------------------------------------------
// 2: Robot POV camera
// ---------------------------------------------------------------------------
class RobotPovCamera : public Camera {
public:
    RobotPovCamera() = default;

    void updateRobot(const Robot& robot, double dt);
    void onActivate() override;

    Vec3 eye() const override { return eye_; }
    Vec3 target() const override { return target_; }

private:
    Vec3 eye_{};
    Vec3 target_{};
    float bobPhase_ = 0.0f;
};

// ---------------------------------------------------------------------------
// 3: Chase camera
// ---------------------------------------------------------------------------
class ChaseCamera : public Camera {
public:
    ChaseCamera();

    void updateRobot(const Robot& robot, double dt);
    void onWheel(int direction) override;
    void onMouseDrag(float dx, float dy) override;
    void onActivate() override;

    Vec3 eye() const override { return eye_; }
    Vec3 target() const override { return target_; }
    float distance() const { return distance_; }

private:
    Vec3 eye_{};
    Vec3 target_{};
    float distance_ = cfg::kChaseCameraDistance;
    float height_ = cfg::kChaseCameraHeight;
    float yawOffsetDeg_ = 0.0f;
    bool initialized_ = false;
};

// ---------------------------------------------------------------------------
// 4: Free-fly camera
// ---------------------------------------------------------------------------
class FreeFlyCamera : public Camera {
public:
    FreeFlyCamera();

    void update(const InputState& input, double dt) override;
    void onMouseDrag(float dx, float dy) override;

    Vec3 eye() const override { return position_; }
    Vec3 target() const override { return position_ + forwardDirection(); }
    const Vec3& position() const { return position_; }
    float yawDeg() const { return yawDeg_; }
    float pitchDeg() const { return pitchDeg_; }

private:
    Vec3 forwardDirection() const;

    Vec3 position_;
    float yawDeg_ = cfg::kFreeFlyStartYawDeg;
    float pitchDeg_ = cfg::kFreeFlyStartPitchDeg;
};

// ---------------------------------------------------------------------------
// 5: Cinematic flythrough camera
// ---------------------------------------------------------------------------
class FlythroughCamera : public Camera {
public:
    FlythroughCamera();

    void update(const InputState& input, double dt) override;
    void onActivate() override;

    Vec3 eye() const override { return eye_; }
    Vec3 target() const override { return target_; }
    float splineU() const { return u_; }

private:
    void evaluateSpline();

    Vec3 eye_{};
    Vec3 target_{};
    float u_ = 0.0f;
};

// ---------------------------------------------------------------------------
// Camera selection and smooth transition orchestrator
// ---------------------------------------------------------------------------
enum class CameraMode {
    Overview = 1,
    RobotPOV = 2,
    Chase = 3,
    FreeFly = 4,
    Flythrough = 5,
    DockView = 6,
};

class CameraController {
public:
    CameraController();

    void apply(int viewportWidth, int viewportHeight) const;
    void update(const InputState& input, double dt, const std::vector<Robot>& robots);

    void setMode(CameraMode mode);
    CameraMode mode() const { return mode_; }
    const char* modeName() const;

    void cycleSelectedRobot(bool reverse, int robotCount);
    void setSelectedRobotIndex(int index, int robotCount);
    int selectedRobotIndex() const { return selectedRobotIndex_; }

    Camera& active();
    const Camera& active() const;

    Vec3 currentEye() const { return currentEye_; }
    Vec3 currentTarget() const { return currentTarget_; }
    Vec3 forward() const {
        Vec3 dir{currentTarget_.x - currentEye_.x,
                 currentTarget_.y - currentEye_.y,
                 currentTarget_.z - currentEye_.z};
        const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
        if (len > 1e-4f) {
            return {dir.x / len, dir.y / len, dir.z / len};
        }
        return {0.0f, 0.0f, 1.0f};
    }
    Vec3 up() const { return Vec3{0.0f, 1.0f, 0.0f}; }
    bool isTransitioning() const { return transitionActive_; }

private:
    void startTransition(const Vec3& fromEye, const Vec3& fromTarget);

    OrbitCamera overview_;
    RobotPovCamera pov_;
    ChaseCamera chase_;
    FreeFlyCamera freeFly_;
    FlythroughCamera flythrough_;
    OrbitCamera dock_;

    CameraMode mode_ = CameraMode::Overview;
    int selectedRobotIndex_ = 0;

    // Smooth transition state
    mutable Vec3 currentEye_{};
    mutable Vec3 currentTarget_{};
    Vec3 transitionStartEye_{};
    Vec3 transitionStartTarget_{};
    float transitionTimer_ = 0.0f;
    float transitionDuration_ = cfg::kCameraTransitionDuration;
    bool transitionActive_ = false;
};
