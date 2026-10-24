// render/camera.h
// Camera interface and the two Phase 1 cameras: overview orbit and free-fly.
//
// A Camera owns only view parameters. Camera::apply() sets the OpenGL
// projection and model-view matrices; it never changes simulation state.
#pragma once

#include "config.h"
#include "math_utils.h"

class InputState;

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

protected:
    virtual void applyView() const = 0;

    float fovYDeg_ = cfg::kCameraFovYDeg;
    float nearPlane_ = cfg::kCameraNearPlane;
    float farPlane_ = cfg::kCameraFarPlane;
};

// ---------------------------------------------------------------------------
// Overview orbit camera
// ---------------------------------------------------------------------------
class OrbitCamera : public Camera {
public:
    OrbitCamera();

    void onMouseDrag(float dx, float dy) override;
    void onWheel(int direction) override;

    const Vec3& target() const { return target_; }
    float distance() const { return distance_; }
    float yawDeg() const { return yawDeg_; }
    float pitchDeg() const { return pitchDeg_; }

protected:
    void applyView() const override;

private:
    Vec3 target_;
    float yawDeg_ = cfg::kOverviewStartYawDeg;
    float pitchDeg_ = cfg::kOverviewStartPitchDeg;
    float distance_ = cfg::kOverviewStartDistance;
};

// ---------------------------------------------------------------------------
// Free-fly camera
// ---------------------------------------------------------------------------
class FreeFlyCamera : public Camera {
public:
    FreeFlyCamera();

    void update(const InputState& input, double dt) override;
    void onMouseDrag(float dx, float dy) override;

    const Vec3& position() const { return position_; }
    float yawDeg() const { return yawDeg_; }
    float pitchDeg() const { return pitchDeg_; }

protected:
    void applyView() const override;

private:
    Vec3 forwardDirection() const;

    Vec3 position_;
    float yawDeg_ = cfg::kFreeFlyStartYawDeg;
    float pitchDeg_ = cfg::kFreeFlyStartPitchDeg;
};

// ---------------------------------------------------------------------------
// Camera selection
// ---------------------------------------------------------------------------
enum class CameraMode {
    Overview,
    FreeFly,
};

class CameraController {
public:
    CameraController() = default;

    void apply(int viewportWidth, int viewportHeight) const;
    void update(const InputState& input, double dt);

    void setMode(CameraMode mode);
    CameraMode mode() const { return mode_; }
    const char* modeName() const;

    Camera& active();
    const Camera& active() const;

private:
    OrbitCamera overview_;
    FreeFlyCamera freeFly_;
    CameraMode mode_ = CameraMode::Overview;
};
