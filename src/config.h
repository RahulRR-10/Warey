// config.h
// Central table of every tunable value in the project.
//
// Rule for the whole project: draw code and simulation code must not contain
// magic numbers. Add a named constant here instead.
#pragma once

namespace cfg {

// ---------------------------------------------------------------------------
// Window
// ---------------------------------------------------------------------------
inline constexpr int   kWindowWidth     = 1280;
inline constexpr int   kWindowHeight    = 720;
inline constexpr int   kWindowPosX      = 80;
inline constexpr int   kWindowPosY      = 80;
inline constexpr const char* kWindowTitle = "Autonomous Warehouse Twin";

// ---------------------------------------------------------------------------
// Simulation clock
// ---------------------------------------------------------------------------
// The simulation always advances in fixed 1/60 s ticks, no matter how fast
// the renderer draws. This makes behaviour deterministic and frame-rate
// independent.
inline constexpr double kSimDt                 = 1.0 / 60.0;  // seconds per tick
inline constexpr double kMaxFrameDelta         = 0.1;        // clamp a stalled frame to 100 ms
inline constexpr int    kMaxSimStepsPerFrame   = 8;          // spiral-of-death guard

// ---------------------------------------------------------------------------
// Phase 0 test scene (rotating cube)
// ---------------------------------------------------------------------------
inline constexpr float kCubeSize                 = 1.1f;   // metres
inline constexpr float kCubeRotationDegPerSec    = 35.0f;

inline constexpr float kClearColor[4] = {0.055f, 0.065f, 0.085f, 1.0f};
inline constexpr float kAmbientLight[4] = {0.20f, 0.21f, 0.24f, 1.0f};

// Directional key light for the test cube only. w = 0 means "infinitely far".
// The vector points from the scene towards the light.
inline constexpr float kKeyLightPosition[4] = {0.45f, 1.0f, 0.65f, 0.0f};
inline constexpr float kKeyLightDiffuse[4]  = {1.00f, 0.97f, 0.92f, 1.0f};

// One colour per cube face: +X, -X, +Y, -Y, +Z, -Z.
inline constexpr float kCubeFaceColors[6][3] = {
    {0.91f, 0.45f, 0.16f},  // +X orange
    {0.20f, 0.53f, 0.78f},  // -X blue
    {0.94f, 0.79f, 0.34f},  // +Y yellow
    {0.35f, 0.63f, 0.38f},  // -Y green
    {0.82f, 0.30f, 0.34f},  // +Z red
    {0.48f, 0.38f, 0.68f},  // -Z violet
};

// ---------------------------------------------------------------------------
// World / debug grid (Phase 1)
// The real warehouse grid arrives in Phase 3. For now the debug grid is
// centred on the origin so the test cube sits in the middle of it.
// ---------------------------------------------------------------------------
inline constexpr float kCellSize = 1.5f;   // metres per cell
inline constexpr int   kGridWidth = 24;    // cells along X
inline constexpr int   kGridHeight = 12;   // cells along Z

inline constexpr float kDebugGridY = 0.01f;
inline constexpr float kDebugAxisY = 0.02f;
inline constexpr float kDebugGridLineWidth = 1.0f;
inline constexpr float kDebugAxisLineWidth = 2.5f;
inline constexpr float kDebugAxisLength = 3.0f;
inline constexpr float kDebugGridColor[3] = {0.22f, 0.25f, 0.30f};
inline constexpr float kDebugAxisXColor[3] = {0.90f, 0.25f, 0.25f};
inline constexpr float kDebugAxisYColor[3] = {0.25f, 0.90f, 0.30f};
inline constexpr float kDebugAxisZColor[3] = {0.30f, 0.45f, 0.95f};

// ---------------------------------------------------------------------------
// Cameras (Phase 1)
// ---------------------------------------------------------------------------
inline constexpr float kCameraFovYDeg = 60.0f;
inline constexpr float kCameraNearPlane = 0.1f;
inline constexpr float kCameraFarPlane = 300.0f;

// Overview orbit camera. The target is the centre of the debug world; Phase 3
// will point this at the real warehouse centre.
inline constexpr float kOverviewTarget[3] = {0.0f, 0.55f, 0.0f};
inline constexpr float kOverviewStartYawDeg = 35.0f;
inline constexpr float kOverviewStartPitchDeg = 28.0f;
inline constexpr float kOverviewStartDistance = 9.0f;
inline constexpr float kOverviewMinDistance = 3.0f;
inline constexpr float kOverviewMaxDistance = 60.0f;
inline constexpr float kOverviewMinPitchDeg = 5.0f;   // keeps the eye above the floor
inline constexpr float kOverviewMaxPitchDeg = 85.0f;  // avoids the gimbal pole
inline constexpr float kOverviewOrbitSensitivityDegPerPixel = 0.25f;
inline constexpr float kOverviewZoomFactor = 1.15f;   // per wheel notch

// Free-fly camera.
inline constexpr float kFreeFlyStartPosition[3] = {8.0f, 4.0f, 12.0f};
inline constexpr float kFreeFlyStartYawDeg = -146.0f;
inline constexpr float kFreeFlyStartPitchDeg = -15.0f;
inline constexpr float kFreeFlySpeed = 8.0f;          // metres per second
inline constexpr float kFreeFlyFastMultiplier = 3.0f; // with Shift held
inline constexpr float kFreeFlyLookSensitivityDegPerPixel = 0.12f;
inline constexpr float kFreeFlyMinPitchDeg = -85.0f;
inline constexpr float kFreeFlyMaxPitchDeg = 85.0f;
inline constexpr float kFreeFlyMinHeight = 0.3f;      // never below the floor

// ---------------------------------------------------------------------------
// HUD / window title
// ---------------------------------------------------------------------------
inline constexpr double kFpsUpdateInterval = 0.25;  // seconds between title updates

}  // namespace cfg
