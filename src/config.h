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
// Lighting (Phase 9 LightManager)
// ---------------------------------------------------------------------------
inline constexpr float kClearColor[4] = {0.045f, 0.052f, 0.065f, 1.0f};

// Directional key light (GL_LIGHT0). w = 0 means directional.
inline constexpr float kKeyLightPosition[4]     = {0.45f, 1.0f, 0.65f, 0.0f};
inline constexpr float kKeyLightDiffuse[4]      = {0.65f, 0.65f, 0.60f, 1.0f};
inline constexpr float kKeyLightSpecular[4]     = {0.40f, 0.40f, 0.40f, 1.0f};
inline constexpr float kKeyLightOffDiffuse[4]   = {0.04f, 0.04f, 0.06f, 1.0f};
inline constexpr float kKeyLightEmergency[4]    = {0.38f, 0.04f, 0.04f, 1.0f};

// Center warm positional light (GL_LIGHT1).
inline constexpr float kCenterLightDiffuse[4]   = {0.85f, 0.82f, 0.72f, 1.0f};
inline constexpr float kCenterLightSpecular[4]  = {0.70f, 0.68f, 0.60f, 1.0f};
inline constexpr float kCenterLightEmergency[4] = {0.55f, 0.04f, 0.04f, 1.0f};
inline constexpr float kCenterLightAttenuationConst  = 1.0f;
inline constexpr float kCenterLightAttenuationLinear = 0.018f;
inline constexpr float kCenterLightAttenuationQuad   = 0.0012f;

// Fill light (Phase 0 fallback compatibility)
inline constexpr float kFillLightPosition[4] = {-0.45f, 0.65f, -0.55f, 0.0f};
inline constexpr float kFillLightDiffuse[4]  = {0.30f, 0.31f, 0.35f, 1.0f};

// Ambient light levels
inline constexpr float kAmbientLight[4]          = {0.18f, 0.18f, 0.20f, 1.0f};
inline constexpr float kAmbientLightCeilingOff[4]= {0.05f, 0.05f, 0.06f, 1.0f};
inline constexpr float kAmbientLightEmergency[4] = {0.12f, 0.02f, 0.02f, 1.0f};

// Headlights (GL_LIGHT2 - GL_LIGHT7 spotlights)
inline constexpr float kHeadlightCutoffDeg          = 30.0f;
inline constexpr float kHeadlightExponent           = 18.0f;
inline constexpr float kHeadlightAttenuationConst   = 1.0f;
inline constexpr float kHeadlightAttenuationLinear  = 0.06f;
inline constexpr float kHeadlightAttenuationQuad    = 0.015f;
inline constexpr float kHeadlightDiffuse[4]         = {1.0f, 0.96f, 0.88f, 1.0f};
inline constexpr float kHeadlightSpecular[4]        = {1.0f, 0.98f, 0.92f, 1.0f};
inline constexpr float kHeadlightHysteresisMargin   = 2.0f;   // meters
inline constexpr float kHeadlightFadeSeconds        = 0.25f;  // smooth fade in/out
inline constexpr float kHeadlightOffsetY            = 0.32f;
inline constexpr float kHeadlightOffsetZ            = 0.45f;
inline constexpr float kHeadlightPitchDeg           = -8.0f;  // slight dip to pool on floor/racks

// Amber beacon rotating sweep light (GL_LIGHT7 / nearest robot)
inline constexpr float kBeaconSweepCutoffDeg        = 35.0f;
inline constexpr float kBeaconSweepExponent         = 12.0f;
inline constexpr float kBeaconSweepDiffuse[4]       = {1.0f, 0.62f, 0.08f, 1.0f};
inline constexpr float kBeaconSweepSpecular[4]      = {1.0f, 0.70f, 0.15f, 1.0f};
inline constexpr float kBeaconEmergencySpeedMult    = 3.0f;

// Materials
inline constexpr float kMaterialSpecular[4]         = {0.18f, 0.18f, 0.18f, 1.0f};
inline constexpr float kMaterialShininess           = 24.0f;

inline constexpr float kMaterialSteelSpecular[4]    = {0.75f, 0.78f, 0.85f, 1.0f};
inline constexpr float kMaterialSteelShininess      = 64.0f;

inline constexpr float kMaterialCardboardSpecular[4]= {0.04f, 0.04f, 0.04f, 1.0f};
inline constexpr float kMaterialCardboardShininess  = 4.0f;

inline constexpr float kMaterialPaintSpecular[4]    = {0.45f, 0.45f, 0.45f, 1.0f};
inline constexpr float kMaterialPaintShininess      = 32.0f;

inline constexpr float kMaterialFloorSpecular[4]    = {0.15f, 0.15f, 0.15f, 1.0f};
inline constexpr float kMaterialFloorShininess      = 16.0f;

// Ceiling light fixtures
inline constexpr float kLightStripColor[3]          = {1.0f, 0.96f, 0.82f};
inline constexpr float kLightStripOffColor[3]       = {0.12f, 0.12f, 0.12f};
inline constexpr float kLightStripEmergencyColor[3] = {0.95f, 0.15f, 0.15f};

// ---------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------
inline constexpr const char* kTextureDir = "assets/textures";

// Physical texel density: one texture repeat per N metres.
inline constexpr float kFloorMetersPerRepeat = 3.0f;
inline constexpr float kPropMetersPerRepeat = 1.0f;
inline constexpr float kWheelMetersPerRepeat = 0.8f;
inline constexpr float kWallMetersPerRepeat = 3.0f;
inline constexpr float kCeilingMetersPerRepeat = 3.0f;
inline constexpr float kRackMetersPerRepeat = 1.0f;
inline constexpr float kLaneMetersPerRepeat = 1.0f;
inline constexpr float kHazardMetersPerRepeat = 0.8f;
inline constexpr float kGrimeMetersPerRepeat = 3.0f;

// ---------------------------------------------------------------------------
// World grid and map (build-plan section 5)
// ---------------------------------------------------------------------------
inline constexpr float kCellSize = 1.5f;   // metres per cell
inline constexpr int   kGridWidth = 24;    // cells along X
inline constexpr int   kGridHeight = 12;   // cells along Z

inline constexpr char kMapRows[kGridHeight][kGridWidth + 1] = {
    "C.C.C.C.C...............",
    "........................",
    "..##..##..##..##.....BBB",
    "..##..##..##..##.....BBB",
    "..##..##..##..##.....BBB",
    "..##..##..##..##.....BBB",
    ".....................BBB",
    ".....................BBB",
    "..##..##..##..##.....BBB",
    "..##..##..##..##........",
    "..##..##..##..##........",
    "........................",
};

// Rack storage levels
inline constexpr int   kRackLevels = 4;
inline constexpr float kRackShelfHeights[kRackLevels] = {0.30f, 1.20f, 2.10f, 3.00f};
inline constexpr float kRackHeight = 3.60f;
inline constexpr float kRackUprightSize = 0.08f;
inline constexpr float kRackBeamHeight = 0.08f;
inline constexpr float kRackBeamThickness = 0.06f;
inline constexpr float kRackTopBeamY = 3.54f;
inline constexpr float kRackFillRatio = 0.60f;
inline constexpr unsigned int kInventorySeed = 20261024u;

inline constexpr float kBoxSize[3] = {0.60f, 0.40f, 0.50f};
inline constexpr float kShelfPlateMargin = 0.10f;
inline constexpr float kShelfPlateThickness = 0.05f;

inline constexpr float kCeilingHeight = 6.0f;

// One-cell margin around the map
inline constexpr float kFloorOriginX = -kCellSize;
inline constexpr float kFloorOriginZ = -kCellSize;
inline constexpr float kFloorWidth = (kGridWidth + 2) * kCellSize;
inline constexpr float kFloorDepth = (kGridHeight + 2) * kCellSize;
inline constexpr float kWarehouseWidth = kGridWidth * kCellSize;
inline constexpr float kWarehouseDepth = kGridHeight * kCellSize;
inline constexpr float kWarehouseCenterX = 0.5f * kWarehouseWidth;
inline constexpr float kWarehouseCenterZ = 0.5f * kWarehouseDepth;
inline constexpr float kWallHeight = kCeilingHeight;

// Floor/ceiling tessellation
inline constexpr int kFloorSubdivX = 26;
inline constexpr int kFloorSubdivZ = 14;
inline constexpr int kWallSubdivLength = 26;
inline constexpr int kWallSubdivHeight = 4;
inline constexpr int kCeilingSubdivX = 26;
inline constexpr int kCeilingSubdivZ = 14;

// ---------------------------------------------------------------------------
// Warehouse geometry (Phase 3)
// ---------------------------------------------------------------------------
inline constexpr float kDecalY = 0.012f;
inline constexpr float kDecalLayerStep = 0.001f;
inline constexpr float kBayApronLift = 0.0015f;
inline constexpr float kHazardDecalLift = 0.002f;
inline constexpr float kLaneWidth = 0.50f;
inline constexpr float kBayHazardWidth = 0.50f;
inline constexpr float kChargerHazardSize = 1.30f;
inline constexpr float kBayDecalInset = 0.20f;
inline constexpr float kBayDecalColor[4] = {0.12f, 0.28f, 0.45f, 0.20f};

inline constexpr float kConveyorBeltY = 0.78f;
inline constexpr float kConveyorBeltWidth = 0.90f;
inline constexpr float kConveyorScrollSpeed = 0.35f; // texture repeats per second
inline constexpr float kConveyorMetersPerRepeat = 0.8f;
inline constexpr float kConveyorEndMargin = 0.15f;
inline constexpr float kConveyorFrameY = 0.70f;
inline constexpr float kConveyorRailGap = 0.06f;
inline constexpr float kConveyorRailHeight = 0.10f;
inline constexpr float kConveyorRailThickness = 0.08f;
inline constexpr float kConveyorLegSize = 0.08f;

// Outbound logistics & Delivery Trucks (3 Dock Bays)
inline constexpr float kConveyorBeltSpeedMps = 1.35f;  // m/s package speed on rollers
inline constexpr float kDockPortalMinZ = 2.40f;
inline constexpr float kDockPortalMaxZ = 14.10f;
inline constexpr float kDockPortalHeight = 3.80f;
inline constexpr float kDockCollectorX = 36.60f; // Transfer threshold into truck
inline constexpr float kTruckDockX = 37.40f;     // Parked position X
inline constexpr float kTruckDepartSpeed = 5.5f; // m/s forward acceleration
inline constexpr float kTruckReverseSpeed = 3.5f;// m/s reversing speed
inline constexpr float kTruckMaxX = 66.0f;       // Distance before turn-around
inline constexpr int   kTruckBoxCapacity = 6;    // Boxes before auto-dispatch
inline constexpr int   kTruckCount = 3;
inline constexpr float kTruckBayZ[kTruckCount] = {4.50f, 8.25f, 12.00f};
inline constexpr float kTruckCabColors[kTruckCount][3] = {
    {0.85f, 0.12f, 0.15f}, // Bay 1: Metallic Crimson Red
    {0.08f, 0.38f, 0.88f}, // Bay 2: Metallic Cobalt Blue
    {0.08f, 0.62f, 0.32f}, // Bay 3: Metallic Emerald Green
};
inline constexpr int   kTruckInitialNumbers[kTruckCount] = {101, 102, 103};

inline constexpr int kPalletCount = 4;
inline constexpr float kPalletPositions[kPalletCount][2] = {
    {29.25f, 13.50f},
    {30.75f, 13.50f},
    {29.25f, 15.00f},
    {30.75f, 15.00f},
};
inline constexpr float kPalletSize[3] = {1.20f, 0.15f, 1.00f};
inline constexpr float kPalletY = 0.075f;

inline constexpr int kGrimePatchCount = 5;
inline constexpr float kGrimePatchPositions[kGrimePatchCount][2] = {
    {4.50f, 4.50f},
    {13.50f, 14.50f},
    {27.00f, 3.00f},
    {33.00f, 15.00f},
    {19.50f, 9.00f},
};
inline constexpr float kGrimePatchSize = 3.0f;

inline constexpr float kChargerBaseSize[3] = {0.80f, 0.90f, 0.60f};
inline constexpr float kChargerPanelSize[3] = {0.52f, 0.28f, 0.03f};
inline constexpr float kChargerPanelY = 0.64f;
inline constexpr float kChargerPanelZOffset = 0.315f;
inline constexpr float kChargerPanelColor[3] = {0.15f, 1.0f, 0.35f};

inline constexpr float kLightStripY = 5.97f;
inline constexpr float kLightStripWidth = 0.35f;

// ---------------------------------------------------------------------------
// Shuttle robot (Phase 4)
// ---------------------------------------------------------------------------
inline constexpr float kRobotBodyWidth = 0.90f;
inline constexpr float kRobotBodyHeight = 0.35f;
inline constexpr float kRobotBodyDepth = 0.90f;
inline constexpr float kRobotBodyBottomY = 0.18f;

inline constexpr float kRobotDeckWidth = 0.78f;
inline constexpr float kRobotDeckHeight = 0.10f;
inline constexpr float kRobotDeckDepth = 0.78f;
inline constexpr float kRobotDeckTopY =
    kRobotBodyBottomY + kRobotBodyHeight + kRobotDeckHeight;  // 0.63 m

inline constexpr float kRobotWheelRadius = 0.13f;
inline constexpr float kRobotWheelWidth = 0.09f;
inline constexpr float kRobotWheelX = 0.44f;
inline constexpr float kRobotWheelZ = 0.30f;
inline constexpr int   kRobotWheelSegments = 20;
inline constexpr float kRobotWheelHubRadius = 0.045f;
inline constexpr float kRobotWheelHubWidth = 0.02f;

inline constexpr float kRobotSteelMetersPerRepeat = 0.60f;
inline constexpr float kRobotSteelColor[3] = {0.38f, 0.41f, 0.45f};
inline constexpr float kRobotDarkSteelColor[3] = {0.16f, 0.18f, 0.20f};
inline constexpr float kRobotHubColor[3] = {0.22f, 0.24f, 0.27f};

inline constexpr float kRobotPlatformWidth = 0.98f;
inline constexpr float kRobotPlatformDepth = 0.88f;
inline constexpr float kRobotPlatformThickness = 0.06f;
inline constexpr float kRobotLiftMin = 0.80f;   // retracted platform surface
inline constexpr float kRobotLiftMax = 3.30f;   // top rack level + clearance
inline constexpr float kRobotLiftSpeed = 1.5f;  // m/s

inline constexpr float kRobotScissorX = 0.31f;
inline constexpr float kRobotScissorBaseZ = 0.32f;
inline constexpr float kRobotScissorPlatformZ = 0.32f;
inline constexpr float kRobotScissorArmThickness = 0.06f;
inline constexpr float kRobotScissorBaseY = kRobotDeckTopY + 0.01f;

inline constexpr float kRobotMastWidth = 0.10f;
inline constexpr float kRobotMastDepth = 0.10f;
inline constexpr float kRobotMastZ = -0.32f;
inline constexpr float kRobotMastSleeveSize = 0.16f;
inline constexpr float kRobotMastSleeveHeight = 0.10f;

inline constexpr float kRobotPlatformRailHeight = 0.08f;
inline constexpr float kRobotPlatformRailThickness = 0.03f;
inline constexpr float kRobotForkWidth = 0.08f;
inline constexpr float kRobotForkHeight = 0.05f;
inline constexpr float kRobotForkLength = 0.52f;
inline constexpr float kRobotForkX = 0.26f;
inline constexpr float kRobotForkYOffset = 0.01f;
inline constexpr float kRobotCarriedBoxYOffset = 0.005f;
inline constexpr float kRobotCarriedBoxZ = 0.05f;

inline constexpr float kRobotWarningWidth = 0.32f;
inline constexpr float kRobotWarningHeight = 0.24f;
inline constexpr float kRobotWarningYOffset = 0.04f;
inline constexpr float kRobotDecalOffset = 0.002f;

inline constexpr float kRobotBeaconBaseSize = 0.20f;
inline constexpr float kRobotBeaconBaseHeight = 0.07f;
inline constexpr float kRobotBeaconRadius = 0.10f;
inline constexpr float kRobotBeaconDomeHeight = 0.10f;
inline constexpr float kRobotBeaconZ = -0.30f;
inline constexpr int   kRobotBeaconRings = 4;
inline constexpr int   kRobotBeaconSegments = 16;
inline constexpr float kRobotBeaconColor[3] = {1.0f, 0.52f, 0.06f};
inline constexpr float kRobotBeaconVaneColor[3] = {1.0f, 0.85f, 0.35f};
inline constexpr float kRobotBeaconVaneLength = 0.16f;
inline constexpr float kRobotBeaconVaneWidth = 0.05f;
inline constexpr float kRobotBeaconVaneHeight = 0.05f;
inline constexpr float kRobotBeaconVaneOffset = 0.09f;

// ---------------------------------------------------------------------------
// Robot motion and task scene (Phase 6)
// ---------------------------------------------------------------------------
inline constexpr float kRobotMaxSpeed = 2.0f;          // m/s
inline constexpr float kRobotAcceleration = 3.0f;      // m/s^2
inline constexpr float kRobotTurnRate = 3.14159265358979323846f;  // 180 deg/s
inline constexpr float kRobotHeadingTolerance = 0.02f; // radians
inline constexpr float kRobotBatteryPerMeter = 0.0015f;
inline constexpr float kRobotBatteryPerLiftMeter = 0.006f;
inline constexpr float kRobotInitialBattery = 0.92f;
inline constexpr float kRobotLowBatteryThreshold = 0.20f;
inline constexpr float kRobotChargedThreshold = 0.90f;
inline constexpr float kRobotChargeRatePerSecond = 0.07f;  // ~10s from 20% to 90%
inline constexpr float kRobotBeaconGreenColor[3] = {0.20f, 1.0f, 0.35f};
inline constexpr float kRobotBeaconRedColor[3]   = {1.0f, 0.15f, 0.15f};
inline constexpr int   kMaxFleetRobots = 20;
inline constexpr float kRobotBeaconSpeed = 3.2f;       // rad/s
inline constexpr float kRobotPickSeconds = 0.50f;      // transfer dwell
inline constexpr float kRobotDropSeconds = 0.50f;      // drop dwell

inline constexpr int kRobotSpawnX = 20;
inline constexpr int kRobotSpawnZ = 11;
inline constexpr int kRobotBayAccessX = 20;
inline constexpr int kRobotBayAccessZ = 6;
inline constexpr int kRobotBayDropX = 21;
inline constexpr int kRobotBayDropZ = 6;

// Phase 8 parallel bay stations
inline constexpr int kBayStationCount = 7;
inline constexpr int kRobotBayAccessCells[kBayStationCount][2] = {
    {20, 2}, {20, 3}, {20, 4}, {20, 5},
    {20, 6}, {20, 7}, {20, 8},
};
inline constexpr int kRobotBayDropCells[kBayStationCount][2] = {
    {21, 2}, {21, 3}, {21, 4}, {21, 5},
    {21, 6}, {21, 7}, {21, 8},
};

inline constexpr int kRobotMinPickLevel = 1;
inline constexpr unsigned int kRobotRandomSeed = 20261024u;
inline constexpr int kBayDropVisualLimit = 6;

// Fleet and orders
inline constexpr int kRobotCount = 4;
inline constexpr int kRobotSpawnCells[kRobotCount][2] = {
    {20, 11},
    {21, 11},
    {22, 11},
    {23, 11},
};
inline constexpr unsigned int kTaskRandomSeed = 20261024u;
inline constexpr float kTaskAutoRatePerSecond = 0.10f;  // 6 orders/min
inline constexpr bool kTaskAutoStartEnabled = true;
inline constexpr int kTaskInitialOrders = 4;
inline constexpr float kStatsPrintIntervalSeconds = 5.0f;
inline constexpr float kStatsWindowSeconds = 60.0f;

// Traffic and parking
inline constexpr float kRobotWaitTimeoutSeconds = 1.5f;
inline constexpr int kRobotMaxReplans = 5;
inline constexpr int kTrafficWindowSteps = 16;
inline constexpr float kTrafficCongestionRadius = 3;
inline constexpr float kTrafficYieldProbability = 0.7f;
inline constexpr int kDeadlockDetectionWindow = 180;
inline constexpr float kDeadlockTeleportTimeout = 10.0f;
inline constexpr int kTrafficPriorityLevels = 4;
inline constexpr float kRobotMinWaitBeforeReplan = 0.5f;
inline constexpr int kTrafficMaxConcurrentAisle = 3;
inline constexpr int kStressRobotCount = 12;
inline constexpr int kParkingCellCount = 12;
inline constexpr int kParkingCells[kParkingCellCount][2] = {
    {16, 8}, {17, 8}, {18, 8}, {19, 8},
    {16, 9}, {17, 9}, {18, 9}, {19, 9},
    {16, 10}, {17, 10}, {18, 10}, {19, 10},
};
inline constexpr float kStressOrderRatePerSecond = 2.0f;
inline constexpr int kStressDurationSeconds = 300;

// Phase 4 test scene constants
inline constexpr float kRobotDemoCenterX = 27.75f;
inline constexpr float kRobotDemoCenterZ = 12.75f;
inline constexpr float kRobotDemoRadius = 2.80f;
inline constexpr float kRobotDemoAngularSpeed = 0.22f;
inline constexpr float kRobotDemoLiftPeriod = 14.0f;
inline constexpr float kRobotDemoBeaconSpeed = 3.2f;
inline constexpr float kRobotDemoStartBattery = 0.87f;

// ---------------------------------------------------------------------------
// Debug overlay (Phase 1)
// ---------------------------------------------------------------------------
inline constexpr float kDebugGridY = 0.030f;
inline constexpr float kDebugAxisY = 0.040f;
inline constexpr float kDebugGridLineWidth = 1.0f;
inline constexpr float kDebugAxisLineWidth = 2.5f;
inline constexpr float kDebugAxisLength = 4.0f;
inline constexpr float kDebugGridColor[3] = {0.22f, 0.25f, 0.30f};
inline constexpr float kDebugAxisXColor[3] = {0.90f, 0.25f, 0.25f};
inline constexpr float kDebugAxisYColor[3] = {0.25f, 0.90f, 0.30f};
inline constexpr float kDebugAxisZColor[3] = {0.30f, 0.45f, 0.95f};

// ---------------------------------------------------------------------------
// Pathfinding overlay (Phase 5)
// ---------------------------------------------------------------------------
inline constexpr int   kPathDemoStartX = 3;
inline constexpr int   kPathDemoStartZ = 9;
inline constexpr int   kPathDemoGoalX = 20;
inline constexpr int   kPathDemoGoalZ = 6;

inline constexpr float kPathY = 0.045f;
inline constexpr float kPathGlowLineWidth = 9.0f;
inline constexpr float kPathCoreLineWidth = 3.0f;
inline constexpr float kPathGlowColor[4] = {0.05f, 0.55f, 0.90f, 0.22f};
inline constexpr float kPathCoreColor[4] = {0.35f, 0.95f, 1.00f, 0.95f};
inline constexpr float kPathTurnPointSize = 7.0f;
inline constexpr float kPathTurnColor[4] = {1.00f, 0.80f, 0.18f, 1.00f};
inline constexpr float kPathEndpointSize = 11.0f;
inline constexpr float kPathStartColor[4] = {0.25f, 1.00f, 0.45f, 1.00f};
inline constexpr float kPathGoalColor[4] = {1.00f, 0.35f, 0.22f, 1.00f};

// ---------------------------------------------------------------------------
// Cameras (Phase 1 & Phase 10)
// ---------------------------------------------------------------------------
inline constexpr float kCameraFovYDeg = 60.0f;
inline constexpr float kCameraNearPlane = 0.1f;
inline constexpr float kCameraFarPlane = 300.0f;
inline constexpr float kCameraTransitionDuration = 0.8f; // seconds

// 1: Overview orbit camera
inline constexpr float kOverviewTarget[3] = {
    kWarehouseCenterX, 1.40f, kWarehouseCenterZ
};
inline constexpr float kOverviewStartYawDeg = 35.0f;
inline constexpr float kOverviewStartPitchDeg = 35.0f;
inline constexpr float kOverviewStartDistance = 34.0f;
inline constexpr float kOverviewMinDistance = 3.0f;
inline constexpr float kOverviewMaxDistance = 90.0f;
inline constexpr float kOverviewMinPitchDeg = 5.0f;
inline constexpr float kOverviewMaxPitchDeg = 85.0f;
inline constexpr float kOverviewOrbitSensitivityDegPerPixel = 0.25f;
inline constexpr float kOverviewZoomFactor = 1.15f;

// 2: Robot POV camera
inline constexpr float kRobotPovEyeY = 0.52f;
inline constexpr float kRobotPovEyeZ = 0.42f;
inline constexpr float kRobotPovLiftEyeRatio = 0.90f;
inline constexpr float kRobotPovRackTiltRatio = 0.22f;
inline constexpr float kRobotPovBobFrequency = 10.0f;
inline constexpr float kRobotPovBobAmplitude = 0.025f;

// 3: Chase camera
inline constexpr float kChaseCameraDistance = 4.2f;
inline constexpr float kChaseCameraHeight = 2.2f;
inline constexpr float kChaseCameraSpringRate = 7.0f;
inline constexpr float kChaseCameraTargetLift = 0.70f;
inline constexpr float kChaseCameraMinDistance = 2.5f;
inline constexpr float kChaseCameraMaxDistance = 10.0f;

// 4: Free-fly camera
inline constexpr float kFreeFlyStartPosition[3] = {28.0f, 5.0f, 16.0f};
inline constexpr float kFreeFlyStartYawDeg = -125.0f;
inline constexpr float kFreeFlyStartPitchDeg = -17.0f;
inline constexpr float kFreeFlySpeed = 10.0f;
inline constexpr float kFreeFlyFastMultiplier = 3.0f;
inline constexpr float kFreeFlyLookSensitivityDegPerPixel = 0.12f;
inline constexpr float kFreeFlyMinPitchDeg = -85.0f;
inline constexpr float kFreeFlyMaxPitchDeg = 85.0f;
inline constexpr float kFreeFlyMinHeight = 0.3f;

// 5: Cinematic flythrough camera
inline constexpr float kFlythroughSpeed = 0.22f;
inline constexpr int   kFlythroughWaypointCount = 7;
inline constexpr float kFlythroughWaypoints[kFlythroughWaypointCount][6] = {
    // eye (x, y, z), target (x, y, z)
    { 3.5f, 5.2f, 15.5f,   18.0f, 1.5f,  9.0f }, // 0: High entrance overview
    {10.5f, 1.8f, 10.5f,   18.0f, 1.2f, 10.5f }, // 1: Low gliding along cross-aisle
    {13.5f, 1.6f,  3.8f,   13.5f, 1.2f,  9.0f }, // 2: Flying down vertical rack aisle
    {22.0f, 2.5f,  3.5f,   30.0f, 1.0f,  8.0f }, // 3: Banking into conveyor bay area
    {31.5f, 2.6f, 11.5f,   24.0f, 1.2f, 10.0f }, // 4: Low pass over conveyor drops and pallets
    {24.0f, 4.4f, 15.5f,   12.0f, 1.5f,  6.0f }, // 5: Rising over parking block and chargers
    { 8.0f, 4.8f, 15.5f,   18.0f, 1.5f,  9.0f }, // 6: Loop back high over staging
};

// Selection highlight ring
inline constexpr float kSelectionRingRadius = 0.75f;
inline constexpr float kSelectionRingY = 0.025f;
inline constexpr float kSelectionRingColor[4] = {1.0f, 0.85f, 0.15f, 0.90f};

// ---------------------------------------------------------------------------
// Minimap & HUD (Phase 10)
// ---------------------------------------------------------------------------
inline constexpr int   kMinimapWidth  = 320;
inline constexpr int   kMinimapHeight = 160;
inline constexpr int   kMinimapMargin = 16;

inline constexpr float kMinimapBgColor[4]       = {0.07f, 0.09f, 0.12f, 0.88f};
inline constexpr float kMinimapBorderColor[4]   = {0.35f, 0.45f, 0.55f, 0.90f};
inline constexpr float kMinimapRackColor[4]     = {0.40f, 0.44f, 0.48f, 1.0f};
inline constexpr float kMinimapAisleColor[4]    = {0.12f, 0.15f, 0.18f, 1.0f};
inline constexpr float kMinimapBayColor[4]      = {0.16f, 0.68f, 0.38f, 1.0f};
inline constexpr float kMinimapChargerColor[4]  = {0.90f, 0.78f, 0.20f, 1.0f};
inline constexpr float kMinimapParkingColor[4]  = {0.25f, 0.35f, 0.45f, 1.0f};
inline constexpr float kMinimapPathColor[4]     = {0.15f, 0.75f, 0.95f, 0.65f};

// Robot minimap colors by state
inline constexpr float kMinimapRobotIdle[4]     = {0.60f, 0.64f, 0.68f, 1.0f};
inline constexpr float kMinimapRobotMove[4]     = {0.20f, 0.85f, 0.35f, 1.0f};
inline constexpr float kMinimapRobotAction[4]   = {1.00f, 0.60f, 0.10f, 1.0f};
inline constexpr float kMinimapRobotCarry[4]    = {0.10f, 0.80f, 0.95f, 1.0f};
inline constexpr float kMinimapRobotWait[4]     = {0.95f, 0.20f, 0.20f, 1.0f};

// HUD / window title
inline constexpr double kFpsUpdateInterval = 0.25;

// ---------------------------------------------------------------------------
// Audio (Phase 11)
// ---------------------------------------------------------------------------
inline constexpr const char* kSoundDir = "assets/sounds";
inline constexpr float kAudioMinDistance = 2.0f;
inline constexpr float kAudioMaxDistance = 25.0f;
inline constexpr float kAudioRolloff = 1.0f;
inline constexpr int   kAudioMaxRobotVoices = 8;
inline constexpr float kAudioDefaultMasterVolume = 1.0f;
inline constexpr float kAudioVolumeStep = 0.10f;
inline constexpr float kAudioAmbientVolume = 0.25f;
inline constexpr float kAudioAlarmVolume = 0.70f;
inline constexpr float kAudioConveyorVolume = 0.45f;
inline constexpr float kAudioRobotMotorVolume = 0.35f;
inline constexpr float kAudioRobotBeepVolume = 0.40f;
inline constexpr float kAudioRobotLiftVolume = 0.50f;
inline constexpr float kAudioConveyorPos[3] = {31.5f, 0.75f, 9.0f};

// ---------------------------------------------------------------------------
// Picking & Menus (Phase 12)
// ---------------------------------------------------------------------------
inline constexpr int   kMouseDragThresholdPixels = 4;
inline constexpr float kPickingBoxMargin = 0.05f;
inline constexpr float kHoverHighlightColor[4] = {0.20f, 0.90f, 1.0f, 0.90f};
inline constexpr float kHoverHighlightFill[4]  = {0.10f, 0.60f, 0.95f, 0.25f};

enum MenuAction : int {
    kMenuCamOverview = 1,
    kMenuCamPOV,
    kMenuCamChase,
    kMenuCamFreeFly,
    kMenuCamFlythrough,
    kMenuCamDock,
    kMenuCycleRobot,
    kMenuCycleRobotBack,
    kMenuDispatchOrder,
    kMenuDispatchRush,
    kMenuDispatchRestock,
    kMenuDispatchBatch,
    kMenuDispatchTruck,
    kMenuToggleAutoOrders,
    kMenuToggleBreak,
    kMenuToggleMinimap,
    kMenuTogglePath,
    kMenuToggleDebug,
    kMenuToggleLights,
    kMenuToggleEmergency,
    kMenuToggleHUD,
    kMenuAudioMute,
    kMenuAudioVolUp,
    kMenuAudioVolDown,
    kMenuToggleHelp,
    kMenuToggleFullscreen,
    kMenuToggleFog,
    kMenuToggleShadows,
    kMenuToggleHeatmap,
    kMenuAddRobot,
    kMenuRemoveRobot,
    kMenuSendToCharger,
    kMenuSimSpeedUp,
    kMenuSimSpeedDown,
    kMenuSimPause,
    kMenuExit
};

// ---------------------------------------------------------------------------
// Digital Twin HUD & Dashboard (Phase 13)
// ---------------------------------------------------------------------------
inline constexpr int   kHudEventLogCapacity = 6;
inline constexpr float kHudGraphWindowSeconds = 60.0f;
inline constexpr float kHudPanelBg[4]      = {0.05f, 0.07f, 0.11f, 0.86f};
inline constexpr float kHudPanelBorder[4]  = {0.22f, 0.36f, 0.52f, 0.90f};
inline constexpr float kHudTextNormal[4]   = {0.90f, 0.93f, 0.96f, 1.0f};
inline constexpr float kHudTextMuted[4]    = {0.60f, 0.68f, 0.76f, 0.85f};
inline constexpr float kHudLiveEmerald[4]  = {0.15f, 0.95f, 0.45f, 1.0f};
inline constexpr float kHudAlertRed[4]     = {1.00f, 0.25f, 0.25f, 1.0f};
inline constexpr float kHudAccentGold[4]   = {1.00f, 0.82f, 0.20f, 1.0f};
inline constexpr float kHudAccentCyan[4]   = {0.20f, 0.85f, 1.00f, 1.0f};

// ---------------------------------------------------------------------------
// Effects & Visual Polish (Phase 14)
// ---------------------------------------------------------------------------
inline constexpr float kShadowFloorY = 0.02f;
inline constexpr float kShadowAlpha  = 0.45f;
inline constexpr float kShadowColor[4] = {0.0f, 0.0f, 0.0f, kShadowAlpha};

inline constexpr float kFogDensity = 0.016f;
inline constexpr float kFogColorNormal[4]    = {0.07f, 0.09f, 0.12f, 1.0f};
inline constexpr float kFogColorEmergency[4] = {0.24f, 0.06f, 0.06f, 1.0f};

inline constexpr float kBeaconGlowRadius = 0.45f;
inline constexpr float kLightConeLength = 2.4f;
inline constexpr float kLightConeBaseRadius = 0.55f;
inline constexpr float kLightConeAlpha = 0.22f;

inline constexpr int   kAmbientDustCount = 350;
inline constexpr int   kMaxDynamicSparks = 600;

}  // namespace cfg
