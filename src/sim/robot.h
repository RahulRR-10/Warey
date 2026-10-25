// sim/robot.h
// Shared robot state and the Phase 6 motion/FSM API. The model renderer reads
// this struct but never mutates it; robot.cpp owns simulation changes.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "math_utils.h"
#include "sim/grid.h"

class ReservationManager;

enum class RobotState : std::uint8_t {
    Idle,
    ToRack,
    Align,
    LiftUp,
    Pick,
    LiftDown,
    ToBay,
    WaitForBay,
    Drop,
    ToParking,
    ToCharger,
    Charging,
    Broken,
    Waiting,
    ToInboundBay,
    PickBay,
    WaitForRack,
    ToRackRestock,
    AlignRestock,
    LiftUpRestock,
    DropRack,
    LiftDownRestock,
};

enum class RobotEventType : std::uint8_t {
    None,
    Picked,
    Dropped,
    Failed,
    InboundPicked,
    Restocked,
};

struct RobotEvent {
    RobotEventType type = RobotEventType::None;
    int robotId = -1;
    int taskId = -1;
    Int2 rackCell{-1, -1};
    int rackLevel = -1;
    std::uint8_t variant = 0;
    Int2 bayCell{-1, -1};  // conveyor drop cell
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
    bool isRush = false;
    bool isRestock = false;
    bool carrying = false;
    std::uint8_t carriedVariant = 0;  // 0..2 selects box_cardboard_a/b/c

    // Path and motion. `cell` is the cell the robot is currently centred on or
    // leaving; `pathIdx` points at that cell in `path`. Every move is exactly
    // along the current segment, so the robot never slides sideways.
    std::vector<Int2> path;
    std::vector<Int2> pathTurnPoints;
    std::size_t pathIdx = 0;
    Int2 cell{};
    Int2 nextCell{};
    Int2 homeCell{-1, -1};  // dedicated parking cell
    float waitTimer = 0.0f;
    int replanCount = 0;
    bool waiting = false;

    // Active task. The access cell is the aisle cell where the robot aligns
    // with the rack. The bay access cell is where it stops before dropping onto
    // the conveyor cell.
    Int2 taskRackCell{-1, -1};
    int taskRackLevel = -1;
    Int2 taskAccessCell{-1, -1};
    Int2 taskBayAccessCell{-1, -1};
    Int2 taskBayDropCell{-1, -1};
    float targetLift = 0.0f;
    float stateTimer = 0.0f;
};

// Places a fresh robot at a cell centre with the retracted lift.
void initRobot(Robot& robot, int id, Int2 cell, const Grid& grid, float heading = 0.0f);

// Assigns a pick task and plans the first leg to the rack access cell. Returns
// false (leaving the robot idle) if the robot is busy or no route exists.
bool assignPickTask(Robot& robot,
                    const Grid& grid,
                    int taskId,
                    Int2 rackCell,
                    int level,
                    Int2 accessCell,
                    Int2 bayAccessCell,
                    Int2 bayDropCell,
                    ReservationManager* reservations = nullptr);

// Assigns an inbound restocking task: drives to bay, picks crate, carries to rack, lifts and stores.
bool assignRestockTask(Robot& robot,
                       const Grid& grid,
                       int taskId,
                       Int2 rackCell,
                       int level,
                       Int2 accessCell,
                       Int2 bayAccessCell,
                       Int2 bayPickCell,
                       std::uint8_t variant,
                       ReservationManager* reservations = nullptr);

// Sends an idle robot to its dedicated parking cell. Returns true when the
// robot is already there or a route was started.
bool parkRobot(Robot& robot,
               const Grid& grid,
               Int2 homeCell,
               ReservationManager* reservations = nullptr);

// Finds the nearest available charger cell from the robot's current position.
// Returns {-1, -1} if no charger is reachable or free.
Int2 findNearestFreeCharger(const Robot& robot,
                            const Grid& grid,
                            const std::vector<Robot>& robots,
                            const ReservationManager* reservations = nullptr);

// Sends a robot to the specified charger cell.
bool sendRobotToCharger(Robot& robot,
                        const Grid& grid,
                        Int2 chargerCell,
                        ReservationManager* reservations = nullptr);

// Advances one fixed simulation tick. Events are returned for inventory,
// task-queue and visual bookkeeping; the caller owns those mutations. When a
// reservation manager is supplied, the robot locks the next cell before
// entering it and waits/replans when that cell is owned by another robot.
RobotEvent updateRobot(Robot& robot,
                       const Grid& grid,
                       float dt,
                       ReservationManager* reservations = nullptr,
                       float beaconSpeedMultiplier = 1.0f);
