// picking.cpp
// Mouse picking and hover interaction implementation.
#include "picking.h"

#include <GL/freeglut.h>

#include <cmath>
#include <cstdio>

namespace {

static constexpr std::uint32_t kSlotIdBase = 1;
static constexpr std::uint32_t kRobotIdBase = 10000;

void drawFlatBox(const Vec3& center, const Vec3& size) {
    const float hx = 0.5f * size.x;
    const float hy = 0.5f * size.y;
    const float hz = 0.5f * size.z;

    glBegin(GL_QUADS);
    // +Y (top)
    glVertex3f(center.x - hx, center.y + hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z + hz);
    glVertex3f(center.x - hx, center.y + hy, center.z + hz);
    // -Y (bottom)
    glVertex3f(center.x - hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y - hy, center.z + hz);
    glVertex3f(center.x - hx, center.y - hy, center.z + hz);
    // +Z (front)
    glVertex3f(center.x - hx, center.y - hy, center.z + hz);
    glVertex3f(center.x + hx, center.y - hy, center.z + hz);
    glVertex3f(center.x + hx, center.y + hy, center.z + hz);
    glVertex3f(center.x - hx, center.y + hy, center.z + hz);
    // -Z (back)
    glVertex3f(center.x - hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z - hz);
    glVertex3f(center.x - hx, center.y + hy, center.z - hz);
    // +X (right)
    glVertex3f(center.x + hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z + hz);
    glVertex3f(center.x + hx, center.y - hy, center.z + hz);
    // -X (left)
    glVertex3f(center.x - hx, center.y - hy, center.z - hz);
    glVertex3f(center.x - hx, center.y + hy, center.z - hz);
    glVertex3f(center.x - hx, center.y + hy, center.z + hz);
    glVertex3f(center.x - hx, center.y - hy, center.z + hz);
    glEnd();
}

}  // namespace

void Picker::encodeId(std::uint32_t id, std::uint8_t& r, std::uint8_t& g, std::uint8_t& b) {
    r = static_cast<std::uint8_t>((id >> 16) & 0xFF);
    g = static_cast<std::uint8_t>((id >> 8) & 0xFF);
    b = static_cast<std::uint8_t>(id & 0xFF);
}

std::uint32_t Picker::decodeId(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    return (static_cast<std::uint32_t>(r) << 16) |
           (static_cast<std::uint32_t>(g) << 8) |
           static_cast<std::uint32_t>(b);
}

std::uint32_t Picker::slotToId(int x, int z, int level, int width, int levels) {
    return kSlotIdBase + static_cast<std::uint32_t>((z * width + x) * levels + level);
}

bool Picker::idToSlot(std::uint32_t id, int width, int levels, Int2& rackCell, int& level) {
    if (id < kSlotIdBase || id >= kRobotIdBase) {
        return false;
    }
    const std::uint32_t slotIdx = id - kSlotIdBase;
    level = static_cast<int>(slotIdx % static_cast<std::uint32_t>(levels));
    const std::uint32_t cellIdx = slotIdx / static_cast<std::uint32_t>(levels);
    rackCell.z = static_cast<int>(cellIdx / static_cast<std::uint32_t>(width));
    rackCell.x = static_cast<int>(cellIdx % static_cast<std::uint32_t>(width));
    return true;
}

std::uint32_t Picker::robotToId(int robotIndex) {
    return kRobotIdBase + static_cast<std::uint32_t>(robotIndex);
}

bool Picker::idToRobot(std::uint32_t id, int maxRobots, int& robotIndex) {
    if (id < kRobotIdBase || id >= kRobotIdBase + static_cast<std::uint32_t>(maxRobots)) {
        return false;
    }
    robotIndex = static_cast<int>(id - kRobotIdBase);
    return true;
}

PickResult Picker::pickAt(int screenX,
                          int screenY,
                          int screenWidth,
                          int screenHeight,
                          const Grid& grid,
                          const std::vector<Robot>& robots) {
    PickResult res;
    if (screenX < 0 || screenX >= screenWidth || screenY < 0 || screenY >= screenHeight) {
        return res;
    }

    const int glY = screenHeight - 1 - screenY;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_SCISSOR_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glDisable(GL_DITHER);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    glEnable(GL_SCISSOR_TEST);
    glScissor(screenX, glY, 1, 1);

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 1. Draw rack slots
    const float sx = cfg::kBoxSize[0] + cfg::kPickingBoxMargin;
    const float sy = cfg::kBoxSize[1] + cfg::kPickingBoxMargin;
    const float sz = cfg::kBoxSize[2] + cfg::kPickingBoxMargin;

    for (const Int2& rack : grid.rackCells()) {
        for (int level = 0; level < grid.levels(); ++level) {
            const std::uint32_t id = slotToId(rack.x, rack.z, level, grid.width(), grid.levels());
            std::uint8_t r, g, b;
            encodeId(id, r, g, b);
            glColor3ub(r, g, b);

            const Vec3 c = grid.slotCenter(rack.x, rack.z, level);
            drawFlatBox(c, {sx, sy, sz});
        }
    }

    // 2. Draw robots
    const float rSizeX = 1.0f;
    const float rSizeY = 0.8f;
    const float rSizeZ = 1.0f;

    for (std::size_t i = 0; i < robots.size(); ++i) {
        const std::uint32_t id = robotToId(static_cast<int>(i));
        std::uint8_t r, g, b;
        encodeId(id, r, g, b);
        glColor3ub(r, g, b);

        const Vec3 c = robots[i].pos;
        drawFlatBox({c.x, c.y + 0.5f * rSizeY, c.z}, {rSizeX, rSizeY, rSizeZ});
    }

    GLubyte pixel[4] = {0, 0, 0, 0};
    glReadPixels(screenX, glY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);

    glPopAttrib();

    const std::uint32_t pickedId = decodeId(pixel[0], pixel[1], pixel[2]);
    if (pickedId == 0) {
        res.type = PickTargetType::None;
        return res;
    }

    int robotIdx = -1;
    if (idToRobot(pickedId, static_cast<int>(robots.size()), robotIdx)) {
        res.type = PickTargetType::Robot;
        res.robotIndex = robotIdx;
        return res;
    }

    Int2 rackCell{-1, -1};
    int slotLevel = -1;
    if (idToSlot(pickedId, grid.width(), grid.levels(), rackCell, slotLevel)) {
        if (grid.inBounds(rackCell.x, rackCell.z) && grid.isRack(rackCell.x, rackCell.z)) {
            res.type = PickTargetType::RackSlot;
            res.rackCell = rackCell;
            res.rackLevel = slotLevel;
            return res;
        }
    }

    return res;
}

void Picker::renderHoverHighlight(const Grid& grid,
                                  const PickResult& hover,
                                  double timeSeconds) const {
    if (hover.type != PickTargetType::RackSlot) {
        return;
    }
    if (!grid.inBounds(hover.rackCell.x, hover.rackCell.z) || !grid.isRack(hover.rackCell.x, hover.rackCell.z)) {
        return;
    }

    const Vec3 center = grid.slotCenter(hover.rackCell.x, hover.rackCell.z, hover.rackLevel);
    const float sx = cfg::kBoxSize[0] * 1.08f;
    const float sy = cfg::kBoxSize[1] * 1.08f;
    const float sz = cfg::kBoxSize[2] * 1.08f;
    const float hx = 0.5f * sx;
    const float hy = 0.5f * sy;
    const float hz = 0.5f * sz;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const float pulse = 0.75f + 0.25f * std::sin(static_cast<float>(timeSeconds) * 8.0f);

    // 1. Translucent fill
    glColor4f(cfg::kHoverHighlightFill[0],
              cfg::kHoverHighlightFill[1],
              cfg::kHoverHighlightFill[2],
              cfg::kHoverHighlightFill[3] * pulse);

    glBegin(GL_QUADS);
    glVertex3f(center.x - hx, center.y + hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z + hz);
    glVertex3f(center.x - hx, center.y + hy, center.z + hz);

    glVertex3f(center.x - hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y - hy, center.z + hz);
    glVertex3f(center.x - hx, center.y - hy, center.z + hz);

    glVertex3f(center.x - hx, center.y - hy, center.z + hz);
    glVertex3f(center.x + hx, center.y - hy, center.z + hz);
    glVertex3f(center.x + hx, center.y + hy, center.z + hz);
    glVertex3f(center.x - hx, center.y + hy, center.z + hz);

    glVertex3f(center.x - hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z - hz);
    glVertex3f(center.x - hx, center.y + hy, center.z - hz);

    glVertex3f(center.x + hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z + hz);
    glVertex3f(center.x + hx, center.y - hy, center.z + hz);

    glVertex3f(center.x - hx, center.y - hy, center.z - hz);
    glVertex3f(center.x - hx, center.y + hy, center.z - hz);
    glVertex3f(center.x - hx, center.y + hy, center.z + hz);
    glVertex3f(center.x - hx, center.y - hy, center.z + hz);
    glEnd();

    // 2. Bright pulsating wireframe outline
    glLineWidth(2.5f);
    glColor4f(cfg::kHoverHighlightColor[0],
              cfg::kHoverHighlightColor[1],
              cfg::kHoverHighlightColor[2],
              cfg::kHoverHighlightColor[3] * pulse);

    glBegin(GL_LINE_LOOP);
    glVertex3f(center.x - hx, center.y + hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z + hz);
    glVertex3f(center.x - hx, center.y + hy, center.z + hz);
    glEnd();

    glBegin(GL_LINE_LOOP);
    glVertex3f(center.x - hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y - hy, center.z + hz);
    glVertex3f(center.x - hx, center.y - hy, center.z + hz);
    glEnd();

    glBegin(GL_LINES);
    glVertex3f(center.x - hx, center.y - hy, center.z - hz);
    glVertex3f(center.x - hx, center.y + hy, center.z - hz);

    glVertex3f(center.x + hx, center.y - hy, center.z - hz);
    glVertex3f(center.x + hx, center.y + hy, center.z - hz);

    glVertex3f(center.x + hx, center.y - hy, center.z + hz);
    glVertex3f(center.x + hx, center.y + hy, center.z + hz);

    glVertex3f(center.x - hx, center.y - hy, center.z + hz);
    glVertex3f(center.x - hx, center.y + hy, center.z + hz);
    glEnd();

    glPopAttrib();
}
