// render/robot_model.h
// Hierarchical shuttle robot renderer (Phase 4).
//
// drawRobot() is a pure function of Robot state: it reads the pose, lift,
// wheel/beacon angles and carrying flag, and never writes to the state.
// In Phase 10 POV mode, platformOnly skips the chassis/wheels so the POV view
// is not blocked while keeping the moving lift and carried box visible.
#pragma once

#include "sim/robot.h"

class TextureManager;

void drawRobot(const Robot& robot, const TextureManager& textures, bool platformOnly = false);
