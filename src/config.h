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
// Lighting (temporary until Phase 9's LightManager)
// ---------------------------------------------------------------------------
inline constexpr float kClearColor[4] = {0.045f, 0.052f, 0.065f, 1.0f};
inline constexpr float kAmbientLight[4] = {0.28f, 0.29f, 0.33f, 1.0f};

// Directional key light. w = 0 means "infinitely far"; the vector points from
// the scene towards the light.
inline constexpr float kKeyLightPosition[4] = {0.45f, 1.0f, 0.65f, 0.0f};
inline constexpr float kKeyLightDiffuse[4]  = {0.95f, 0.93f, 0.88f, 1.0f};

// A dim opposite-direction fill keeps the rack backs and side faces readable
// until the Phase 9 lighting pass.
inline constexpr float kFillLightPosition[4] = {-0.45f, 0.65f, -0.55f, 0.0f};
inline constexpr float kFillLightDiffuse[4]  = {0.30f, 0.31f, 0.35f, 1.0f};

// Separate-specular material. Textures are modulated by diffuse lighting and
// the highlight is added afterwards (GL_SEPARATE_SPECULAR_COLOR).
inline constexpr float kMaterialSpecular[4] = {0.18f, 0.18f, 0.18f, 1.0f};
inline constexpr float kMaterialShininess = 24.0f;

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

// Legend: '#' rack, '.' aisle, 'B' delivery bay, 'C' charging station.
// Rows are fixed-width; Grid::generate() validates each row at startup and
// reports malformed rows instead of silently building a broken layout.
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

// Rack storage levels. The shelf height is the top of the supporting beam and
// the bottom of a box stored on that level.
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

// One-cell margin around the map. The floor and walls use these bounds.
inline constexpr float kFloorOriginX = -kCellSize;
inline constexpr float kFloorOriginZ = -kCellSize;
inline constexpr float kFloorWidth = (kGridWidth + 2) * kCellSize;
inline constexpr float kFloorDepth = (kGridHeight + 2) * kCellSize;
inline constexpr float kWarehouseWidth = kGridWidth * kCellSize;
inline constexpr float kWarehouseDepth = kGridHeight * kCellSize;
inline constexpr float kWarehouseCenterX = 0.5f * kWarehouseWidth;
inline constexpr float kWarehouseCenterZ = 0.5f * kWarehouseDepth;
inline constexpr float kWallHeight = kCeilingHeight;

// Floor/ceiling tessellation. About 1.5 m per vertex keeps per-vertex lighting
// smooth once Phase 9 adds real lights.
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
inline constexpr float kLightStripColor[3] = {1.0f, 0.96f, 0.82f};

// ---------------------------------------------------------------------------
// Shuttle robot (Phase 4)
// ---------------------------------------------------------------------------
// The body follows build-plan section 3: 0.9 x 0.35 x 0.9 m. Robot geometry is
// modelled in local space with +Z forward and +Y up. The renderer clamps the
// platform to the lift range but never writes back to the Robot state.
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
inline constexpr float kRobotLiftSpeed = 1.5f;  // m/s, used by Phase 6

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
inline constexpr float kRobotAcceleration = 3.0f;      // m/s^2, used to brake too
inline constexpr float kRobotTurnRate = 3.14159265358979323846f;  // 180 deg/s
inline constexpr float kRobotHeadingTolerance = 0.02f; // radians
inline constexpr float kRobotBatteryPerMeter = 0.0015f;
inline constexpr float kRobotBatteryPerLiftMeter = 0.006f;
inline constexpr float kRobotInitialBattery = 0.92f;
inline constexpr float kRobotBeaconSpeed = 3.2f;       // rad/s
inline constexpr float kRobotPickSeconds = 0.50f;      // transfer dwell
inline constexpr float kRobotDropSeconds = 0.50f;      // drop dwell

// Phase 6 robot geometry and the shared bay approach. The conveyor occupies
// the bay cells, so a robot stops at the adjacent aisle cell (20,6) and
// extends its forks toward the drop cell (21,6). Phase 7 spawns the fleet along
// the bottom cross-aisle; kRobotSpawnX/Z remain the Phase 6 test position.
inline constexpr int kRobotSpawnX = 20;
inline constexpr int kRobotSpawnZ = 11;
inline constexpr int kRobotBayAccessX = 20;
inline constexpr int kRobotBayAccessZ = 6;
inline constexpr int kRobotBayDropX = 21;
inline constexpr int kRobotBayDropZ = 6;

// Phase 8 parallel bay stations. The conveyor has three rows, so three robots
// can approach and unload independently instead of queuing for one cell.
inline constexpr int kBayStationCount = 7;
inline constexpr int kRobotBayAccessCells[kBayStationCount][2] = {
    {20, 2}, {20, 3}, {20, 4}, {20, 5},
    {20, 6}, {20, 7}, {20, 8},
};
inline constexpr int kRobotBayDropCells[kBayStationCount][2] = {
    {21, 2}, {21, 3}, {21, 4}, {21, 5},
    {21, 6}, {21, 7}, {21, 8},
};

// The retracted platform is 0.80 m, above the lowest shelf (0.30 m). Phase 6
// therefore dispatches pick tasks from levels 1-3; level 0 remains visible
// inventory but is deferred until the lift geometry supports a lower pick.
inline constexpr int kRobotMinPickLevel = 1;

inline constexpr unsigned int kRobotRandomSeed = 20261024u;
inline constexpr int kBayDropVisualLimit = 6;

// Phase 7 fleet, order and stats configuration.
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

// Phase 8 traffic and stress-test configuration. The right-hand open area
// holds a 4 x 3 block of dedicated parking cells, away from the rack aisles and
// clear of the conveyor bay.
inline constexpr float kRobotWaitTimeoutSeconds = 1.5f;
inline constexpr int kRobotMaxReplans = 5;

// Cooperative traffic management. Windowed A* uses a time dimension to avoid
// future conflicts; the priority system resolves deadlocks by having lower-
// priority robots yield to higher-priority ones.
inline constexpr int kTrafficWindowSteps = 16;        // time steps for windowed planning
inline constexpr float kTrafficCongestionRadius = 3;  // cells; robots within this radius are "nearby"
inline constexpr float kTrafficYieldProbability = 0.7f; // chance a low-priority robot yields
inline constexpr int kDeadlockDetectionWindow = 180;  // ticks to detect deadlock (3 seconds)
inline constexpr float kDeadlockTeleportTimeout = 10.0f; // seconds before emergency recovery
inline constexpr int kTrafficPriorityLevels = 4;      // idle < toRack < toBay < carrying
inline constexpr float kRobotMinWaitBeforeReplan = 0.5f; // seconds before first replan attempt
inline constexpr int kTrafficMaxConcurrentAisle = 3;  // max robots in same aisle corridor
inline constexpr int kStressRobotCount = 12;
inline constexpr int kParkingCellCount = 12;
inline constexpr int kParkingCells[kParkingCellCount][2] = {
    {16, 8}, {17, 8}, {18, 8}, {19, 8},
    {16, 9}, {17, 9}, {18, 9}, {19, 9},
    {16, 10}, {17, 10}, {18, 10}, {19, 10},
};
inline constexpr float kStressOrderRatePerSecond = 2.0f;  // one order / 0.5 s
inline constexpr int kStressDurationSeconds = 300;

// Phase 4 test scene: one robot patrols a circle in the open staging area so
// the hierarchy, wheel spin and lift can be inspected without the Phase 6 FSM.
inline constexpr float kRobotDemoCenterX = 27.75f;
inline constexpr float kRobotDemoCenterZ = 12.75f;
inline constexpr float kRobotDemoRadius = 2.80f;
inline constexpr float kRobotDemoAngularSpeed = 0.22f;  // rad/s
inline constexpr float kRobotDemoLiftPeriod = 14.0f;    // seconds per cycle
inline constexpr float kRobotDemoBeaconSpeed = 3.2f;    // rad/s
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
// The demo route starts beside a rack and ends in the open staging area. It
// uses the bottom cross-aisle, has three turn points and stays clear of every
// rack cell. T toggles the overlay.
inline constexpr int   kPathDemoStartX = 3;
inline constexpr int   kPathDemoStartZ = 9;
inline constexpr int   kPathDemoGoalX = 20;
inline constexpr int   kPathDemoGoalZ = 6;

inline constexpr float kPathY = 0.045f;  // above the floor decals and debug grid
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
// Cameras (Phase 1)
// ---------------------------------------------------------------------------
inline constexpr float kCameraFovYDeg = 60.0f;
inline constexpr float kCameraNearPlane = 0.1f;
inline constexpr float kCameraFarPlane = 300.0f;

// Overview orbit camera. The target is the centre of the warehouse floor.
inline constexpr float kOverviewTarget[3] = {
    kWarehouseCenterX, 1.40f, kWarehouseCenterZ
};
inline constexpr float kOverviewStartYawDeg = 35.0f;
inline constexpr float kOverviewStartPitchDeg = 35.0f;
inline constexpr float kOverviewStartDistance = 34.0f;
inline constexpr float kOverviewMinDistance = 3.0f;
inline constexpr float kOverviewMaxDistance = 90.0f;
inline constexpr float kOverviewMinPitchDeg = 5.0f;   // keeps the eye above the floor
inline constexpr float kOverviewMaxPitchDeg = 85.0f;  // avoids the gimbal pole
inline constexpr float kOverviewOrbitSensitivityDegPerPixel = 0.25f;
inline constexpr float kOverviewZoomFactor = 1.15f;   // per wheel notch

// Free-fly camera: start inside the open right-hand aisle looking back at the
// rack field. WASD/QE and Shift are handled by FreeFlyCamera.
inline constexpr float kFreeFlyStartPosition[3] = {28.0f, 5.0f, 16.0f};
inline constexpr float kFreeFlyStartYawDeg = -125.0f;
inline constexpr float kFreeFlyStartPitchDeg = -17.0f;
inline constexpr float kFreeFlySpeed = 10.0f;         // metres per second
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
