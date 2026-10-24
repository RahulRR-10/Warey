// render/robot_model.h
// Hierarchical shuttle robot renderer (Phase 4).
//
// drawRobot() is a pure function of Robot state: it reads the pose, lift,
// wheel/beacon angles and carrying flag, and never writes to the state.
#pragma once

#include "sim/robot.h"

class TextureManager;

void drawRobot(const Robot& robot, const TextureManager& textures);
