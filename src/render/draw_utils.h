// render/draw_utils.h
// Textured primitives with correct normals and physical-size UV tiling.
// These replace GLUT's untextured solids, which have no texture coordinates.
#pragma once

#include "math_utils.h"

// Draws a tessellated quad. uAxis and vAxis span the quad from origin; the
// normal is cross(uAxis, vAxis). UVs repeat once per metersPerRepeat metres.
void drawTexturedQuad(const Vec3& origin,
                      const Vec3& uAxis,
                      const Vec3& vAxis,
                      float metersPerRepeat,
                      int subdivU = 1,
                      int subdivV = 1);

// Draws an axis-aligned box centred at center with the given full size.
// Every face is tiled by physical size so texel density is consistent.
void drawTexturedBox(const Vec3& center, const Vec3& size, float metersPerRepeat);

// Draws a cylinder whose axis is +Y, starting at baseCenter. Side UVs follow
// the circumference and height; caps use a physical-size planar mapping.
void drawTexturedCylinder(const Vec3& baseCenter,
                          float radius,
                          float height,
                          int segments,
                          float metersPerRepeat);
