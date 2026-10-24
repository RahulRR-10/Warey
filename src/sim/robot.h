// sim/robot.h
// Shared robot state. The model renderer reads this struct but never mutates
// it; later phases add motion, task and coordination state here.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "math_utils.h"
#include "sim/grid.h"

enum class RobotState : std::uint8_t {
    Idle,
    ToRack,
    Align,
    LiftUp,
    Pick,
    LiftDown,
    ToBay,
    Drop,
    ToCharger,
    Charging,
    Broken,
    Waiting,
};

struct Robot {
    int id = 0;

    // World-space pose. The model's local forward axis is +Z; heading is the
    // rotation around +Y in radians (0 faces +Z, +pi/2 faces +X).
    Vec3 pos{};
    float heading = 0.0f;
    float targetHeading = 0.0f;

    float speed = 0.0f;       // metres per second
    float liftHeight = 0.0f;  // platform surface height above the floor, metres
    float wheelAngle = 0.0f;  // radians; distance travelled / wheel radius
    float beaconAngle = 0.0f; // radians

    float battery = 1.0f;     // 0..1
    RobotState state = RobotState::Idle;
    int taskId = -1;
    bool carrying = false;
    std::uint8_t carriedVariant = 0;  // 0..2 selects box_cardboard_a/b/c

    // Filled by pathfinding/motion in later phases. Kept here now so the
    // renderer and future FSM share one state definition.
    std::vector<Int2> path;
    std::size_t pathIdx = 0;
    Int2 cell{};
    Int2 nextCell{};
    float waitTimer = 0.0f;
};
