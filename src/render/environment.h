// render/environment.h
// Static warehouse geometry and the small amount of per-frame environment
// rendering (inventory boxes, animated conveyor belts, alpha floor decals).
#pragma once

#include "render/textures.h"
#include "sim/grid.h"

class Environment {
public:
    // Compiles the floor, walls, ceiling, racks, pallets, chargers and conveyor
    // frames into one display list. Must be called with a current GL context
    // after textures have loaded.
    void build(const Grid& grid, TextureManager& textures);

    void renderStatic() const;
    void renderLightFixtures(const Grid& grid, bool ceilingLights, bool emergencyMode) const;
    void renderInventory(const Grid& grid, TextureManager& textures) const;
    void renderAnimated(TextureManager& textures, double timeSeconds) const;
    void renderDecals(const Grid& grid, TextureManager& textures) const;

    void shutdown();

private:
    unsigned int staticList_ = 0;
    unsigned int beltList_ = 0;
};
