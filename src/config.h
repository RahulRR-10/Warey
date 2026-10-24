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
inline constexpr float kCameraDistance           = 4.6f;
inline constexpr float kCameraPitchDeg           = 22.0f;
inline constexpr float kFovYDeg                  = 50.0f;
inline constexpr float kNearPlane                = 0.1f;
inline constexpr float kFarPlane                 = 200.0f;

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
// HUD / window title
// ---------------------------------------------------------------------------
inline constexpr double kFpsUpdateInterval = 0.25;  // seconds between title updates

}  // namespace cfg
