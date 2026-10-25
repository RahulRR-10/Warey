// picking.h
// Phase 12 Mouse picking and hover interaction for rack slots and swarm robots.
#pragma once

#include <cstdint>
#include <vector>

#include "config.h"
#include "math_utils.h"
#include "sim/grid.h"
#include "sim/robot.h"

enum class PickTargetType : std::uint8_t {
    None,
    RackSlot,
    Robot
};

struct PickResult {
    PickTargetType type = PickTargetType::None;
    Int2 rackCell{-1, -1};
    int rackLevel = -1;
    int robotIndex = -1;
};

class Picker {
public:
    Picker() = default;

    // Encodes an entity ID (slot or robot) to RGB color bytes
    static void encodeId(std::uint32_t id, std::uint8_t& r, std::uint8_t& g, std::uint8_t& b);

    // Decodes RGB color bytes into an entity ID
    static std::uint32_t decodeId(std::uint8_t r, std::uint8_t g, std::uint8_t b);

    // Computes unique ID for a rack slot
    static std::uint32_t slotToId(int x, int z, int level, int width, int levels);

    // Decodes rack slot from unique ID
    static bool idToSlot(std::uint32_t id, int width, int levels, Int2& rackCell, int& level);

    // Computes unique ID for a robot index
    static std::uint32_t robotToId(int robotIndex);

    // Decodes robot index from unique ID
    static bool idToRobot(std::uint32_t id, int maxRobots, int& robotIndex);

    // Performs single-pixel color-coded picking pass with glScissor clipping
    PickResult pickAt(int screenX,
                      int screenY,
                      int screenWidth,
                      int screenHeight,
                      const Grid& grid,
                      const std::vector<Robot>& robots);

    // Renders glowing 3D highlight wireframe & fill around hovered rack slot
    void renderHoverHighlight(const Grid& grid,
                              const PickResult& hover,
                              double timeSeconds) const;
};
