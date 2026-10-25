// render/robot_model.cpp
// Phase 4 hierarchical shuttle robot: chassis, four spinning wheels, mast,
// scissor lift, level platform, forks, rotating beacon and carried carton.
#include "render/robot_model.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>

#include "config.h"
#include "render/draw_utils.h"
#include "render/lighting.h"
#include "render/textures.h"

namespace {

// A quad with 0..1 UVs. The chassis livery texture is a single painted panel,
// so each face should show the panel once instead of tiling by physical size.
void drawUnitQuad(const Vec3& origin, const Vec3& uAxis, const Vec3& vAxis) {
    const Vec3 normal = normalize(cross(uAxis, vAxis));
    if (lengthSquared(normal) < 1.0e-12f) {
        return;
    }

    glBegin(GL_QUADS);
    glNormal3f(normal.x, normal.y, normal.z);
    glTexCoord2f(0.0f, 0.0f);
    glVertex3f(origin.x, origin.y, origin.z);
    glTexCoord2f(1.0f, 0.0f);
    glVertex3f(origin.x + uAxis.x, origin.y + uAxis.y, origin.z + uAxis.z);
    glTexCoord2f(1.0f, 1.0f);
    glVertex3f(origin.x + uAxis.x + vAxis.x,
               origin.y + uAxis.y + vAxis.y,
               origin.z + uAxis.z + vAxis.z);
    glTexCoord2f(0.0f, 1.0f);
    glVertex3f(origin.x + vAxis.x, origin.y + vAxis.y, origin.z + vAxis.z);
    glEnd();
}

void emitUnitFace(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3,
                  const Vec3& normal) {
    glNormal3f(normal.x, normal.y, normal.z);
    glTexCoord2f(0.0f, 0.0f);
    glVertex3f(p0.x, p0.y, p0.z);
    glTexCoord2f(1.0f, 0.0f);
    glVertex3f(p1.x, p1.y, p1.z);
    glTexCoord2f(1.0f, 1.0f);
    glVertex3f(p2.x, p2.y, p2.z);
    glTexCoord2f(0.0f, 1.0f);
    glVertex3f(p3.x, p3.y, p3.z);
}

// Axis-aligned box with one full copy of the current texture per face.
void drawUnitBox(const Vec3& center, const Vec3& size) {
    const float hx = 0.5f * size.x;
    const float hy = 0.5f * size.y;
    const float hz = 0.5f * size.z;
    const Vec3 c = center;

    glBegin(GL_QUADS);

    emitUnitFace({c.x + hx, c.y - hy, c.z + hz},
                 {c.x + hx, c.y - hy, c.z - hz},
                 {c.x + hx, c.y + hy, c.z - hz},
                 {c.x + hx, c.y + hy, c.z + hz},
                 {1.0f, 0.0f, 0.0f});

    emitUnitFace({c.x - hx, c.y - hy, c.z - hz},
                 {c.x - hx, c.y - hy, c.z + hz},
                 {c.x - hx, c.y + hy, c.z + hz},
                 {c.x - hx, c.y + hy, c.z - hz},
                 {-1.0f, 0.0f, 0.0f});

    emitUnitFace({c.x - hx, c.y + hy, c.z + hz},
                 {c.x + hx, c.y + hy, c.z + hz},
                 {c.x + hx, c.y + hy, c.z - hz},
                 {c.x - hx, c.y + hy, c.z - hz},
                 {0.0f, 1.0f, 0.0f});

    emitUnitFace({c.x - hx, c.y - hy, c.z - hz},
                 {c.x + hx, c.y - hy, c.z - hz},
                 {c.x + hx, c.y - hy, c.z + hz},
                 {c.x - hx, c.y - hy, c.z + hz},
                 {0.0f, -1.0f, 0.0f});

    emitUnitFace({c.x - hx, c.y - hy, c.z + hz},
                 {c.x + hx, c.y - hy, c.z + hz},
                 {c.x + hx, c.y + hy, c.z + hz},
                 {c.x - hx, c.y + hy, c.z + hz},
                 {0.0f, 0.0f, 1.0f});

    emitUnitFace({c.x + hx, c.y - hy, c.z - hz},
                 {c.x - hx, c.y - hy, c.z - hz},
                 {c.x - hx, c.y + hy, c.z - hz},
                 {c.x + hx, c.y + hy, c.z - hz},
                 {0.0f, 0.0f, -1.0f});

    glEnd();
}

// A rectangular beam from a to b. Scissor arms stay in a YZ plane at a fixed
// X, so a rotation around X is sufficient and keeps the helper small.
void drawBeam(const Vec3& a, const Vec3& b, float thickness, float metersPerRepeat) {
    const Vec3 delta = b - a;
    const float beamLength = length(delta);
    if (beamLength <= 1.0e-5f) {
        return;
    }

    const Vec3 midpoint = (a + b) * 0.5f;
    const float angleDeg = radToDeg(std::atan2(delta.z, delta.y));

    glPushMatrix();
    glTranslatef(midpoint.x, midpoint.y, midpoint.z);
    glRotatef(angleDeg, 1.0f, 0.0f, 0.0f);
    drawTexturedBox({0.0f, 0.0f, 0.0f},
                    {thickness, beamLength, thickness},
                    metersPerRepeat);
    glPopMatrix();
}

void drawWheel(const Robot& robot, const TextureManager& textures, float x, float z) {
    const float wheelY = cfg::kRobotWheelRadius;

    textures.bind(TextureId::RobotTire);
    glColor3f(1.0f, 1.0f, 1.0f);
    glPushMatrix();
    glTranslatef(x, wheelY, z);

    // The cylinder helper is +Y. Rotate it onto the X axle, then spin the
    // tread around that axle by wheelAngle.
    glRotatef(radToDeg(std::fmod(robot.wheelAngle, 2.0f * kPi)), 1.0f, 0.0f, 0.0f);
    glRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
    glTranslatef(-0.5f * cfg::kRobotWheelWidth, 0.0f, 0.0f);
    drawTexturedCylinder({0.0f, 0.0f, 0.0f},
                         cfg::kRobotWheelRadius,
                         cfg::kRobotWheelWidth,
                         cfg::kRobotWheelSegments,
                         cfg::kWheelMetersPerRepeat);
    glPopMatrix();
    textures.unbind();

    // A small steel hub cap on the outside of each wheel adds depth at close
    // range and hides the cylinder cap's centre.
    const bool rightSide = x > 0.0f;
    const float hubBaseX = x + (rightSide ? 0.5f : -0.5f) * cfg::kRobotWheelWidth;
    textures.bind(TextureId::RackSteel);
    glColor3fv(cfg::kRobotHubColor);
    glPushMatrix();
    glTranslatef(hubBaseX, wheelY, z);
    glRotatef(rightSide ? -90.0f : 90.0f, 0.0f, 0.0f, 1.0f);
    drawTexturedCylinder({0.0f, 0.0f, 0.0f},
                         cfg::kRobotWheelHubRadius,
                         cfg::kRobotWheelHubWidth,
                         12,
                         cfg::kRobotSteelMetersPerRepeat);
    glPopMatrix();
    glColor3f(1.0f, 1.0f, 1.0f);
    textures.unbind();
}

void drawWarningDecals(const TextureManager& textures) {
    const float frontZ = 0.5f * cfg::kRobotBodyDepth + cfg::kRobotDecalOffset;
    const float rearZ = -frontZ;
    const float halfWidth = 0.5f * cfg::kRobotWarningWidth;
    const float y0 = cfg::kRobotBodyBottomY + cfg::kRobotWarningYOffset;
    const float y1 = y0 + cfg::kRobotWarningHeight;

    textures.bind(TextureId::RobotWarning);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -1.0f);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    drawUnitQuad({-halfWidth, y0, frontZ},
                 {cfg::kRobotWarningWidth, 0.0f, 0.0f},
                 {0.0f, y1 - y0, 0.0f});
    drawUnitQuad({halfWidth, y0, rearZ},
                 {-cfg::kRobotWarningWidth, 0.0f, 0.0f},
                 {0.0f, y1 - y0, 0.0f});

    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    textures.unbind();
}

void drawChassis(const TextureManager& textures) {
    textures.bind(TextureId::RobotBody);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawUnitBox({0.0f,
                 cfg::kRobotBodyBottomY + 0.5f * cfg::kRobotBodyHeight,
                 0.0f},
                {cfg::kRobotBodyWidth, cfg::kRobotBodyHeight, cfg::kRobotBodyDepth});
    textures.unbind();

    textures.bind(TextureId::RackSteel);
    glColor3fv(cfg::kRobotSteelColor);

    // Equipment deck between the painted body and the scissor base.
    drawTexturedBox({0.0f,
                     cfg::kRobotBodyBottomY + cfg::kRobotBodyHeight +
                         0.5f * cfg::kRobotDeckHeight,
                     0.0f},
                    {cfg::kRobotDeckWidth, cfg::kRobotDeckHeight, cfg::kRobotDeckDepth},
                    cfg::kRobotSteelMetersPerRepeat);

    // Dark bumpers and side skirts make the chassis read as a vehicle rather
    // than a plain painted block.
    glColor3fv(cfg::kRobotDarkSteelColor);
    const float bumperZ = 0.5f * cfg::kRobotBodyDepth + 0.025f;
    const float bumperY = cfg::kRobotBodyBottomY + 0.05f;
    drawTexturedBox({0.0f, bumperY, bumperZ},
                    {0.82f * cfg::kRobotBodyWidth, 0.08f, 0.05f},
                    cfg::kRobotSteelMetersPerRepeat);
    drawTexturedBox({0.0f, bumperY, -bumperZ},
                    {0.82f * cfg::kRobotBodyWidth, 0.08f, 0.05f},
                    cfg::kRobotSteelMetersPerRepeat);

    const float skirtX = 0.5f * cfg::kRobotBodyWidth + 0.01f;
    drawTexturedBox({skirtX, cfg::kRobotBodyBottomY + 0.07f, 0.0f},
                    {0.025f, 0.12f, 0.68f * cfg::kRobotBodyDepth},
                    cfg::kRobotSteelMetersPerRepeat);
    drawTexturedBox({-skirtX, cfg::kRobotBodyBottomY + 0.07f, 0.0f},
                    {0.025f, 0.12f, 0.68f * cfg::kRobotBodyDepth},
                    cfg::kRobotSteelMetersPerRepeat);

    glColor3f(1.0f, 1.0f, 1.0f);
    textures.unbind();
}

void drawLift(const Robot& robot, const TextureManager& textures) {
    const float platformY = clampf(robot.liftHeight, cfg::kRobotLiftMin, cfg::kRobotLiftMax);
    const float platformBottom = platformY - cfg::kRobotPlatformThickness;
    const float baseY = cfg::kRobotScissorBaseY;

    textures.bind(TextureId::RackSteel);
    glColor3fv(cfg::kRobotSteelColor);

    // Telescoping central mast. Its visible length follows the platform; the
    // fixed sleeve at the deck hides the joint when the lift is retracted.
    const float mastBottom = cfg::kRobotDeckTopY;
    const float mastTop = std::max(mastBottom + 0.02f, platformBottom - 0.01f);
    const float mastHeight = mastTop - mastBottom;
    drawTexturedBox({0.0f, mastBottom + 0.5f * mastHeight, cfg::kRobotMastZ},
                    {cfg::kRobotMastWidth, mastHeight, cfg::kRobotMastDepth},
                    cfg::kRobotSteelMetersPerRepeat);
    drawTexturedBox({0.0f,
                     mastBottom + 0.5f * cfg::kRobotMastSleeveHeight,
                     cfg::kRobotMastZ},
                    {cfg::kRobotMastSleeveSize,
                     cfg::kRobotMastSleeveHeight,
                     cfg::kRobotMastSleeveSize},
                    cfg::kRobotSteelMetersPerRepeat);

    // Two cross arms per side. The endpoint height comes from liftHeight, so
    // the X closes when the platform is low and opens as it rises. Both arms
    // stay attached to the base and platform pivots and the platform itself
    // remains level.
    for (int side = -1; side <= 1; side += 2) {
        const float x = static_cast<float>(side) * cfg::kRobotScissorX;
        drawBeam({x, baseY, cfg::kRobotScissorBaseZ},
                 {x, platformBottom, -cfg::kRobotScissorPlatformZ},
                 cfg::kRobotScissorArmThickness,
                 cfg::kRobotSteelMetersPerRepeat);
        drawBeam({x, baseY, -cfg::kRobotScissorBaseZ},
                 {x, platformBottom, cfg::kRobotScissorPlatformZ},
                 cfg::kRobotScissorArmThickness,
                 cfg::kRobotSteelMetersPerRepeat);
    }

    glColor3f(1.0f, 1.0f, 1.0f);
    textures.unbind();

    // Platform and its low guard rails.
    textures.bind(TextureId::RackSteel);
    glColor3fv(cfg::kRobotSteelColor);
    drawTexturedBox({0.0f, platformY - 0.5f * cfg::kRobotPlatformThickness, 0.0f},
                    {cfg::kRobotPlatformWidth,
                     cfg::kRobotPlatformThickness,
                     cfg::kRobotPlatformDepth},
                    cfg::kRobotSteelMetersPerRepeat);

    glColor3fv(cfg::kRobotDarkSteelColor);
    const float railY = platformY + 0.5f * cfg::kRobotPlatformRailHeight;
    const float railX = 0.5f * cfg::kRobotPlatformWidth -
                        0.5f * cfg::kRobotPlatformRailThickness;
    const float railZ = -0.5f * cfg::kRobotPlatformDepth +
                        0.5f * cfg::kRobotPlatformRailThickness;
    drawTexturedBox({railX, railY, 0.0f},
                    {cfg::kRobotPlatformRailThickness,
                     cfg::kRobotPlatformRailHeight,
                     cfg::kRobotPlatformDepth},
                    cfg::kRobotSteelMetersPerRepeat);
    drawTexturedBox({-railX, railY, 0.0f},
                    {cfg::kRobotPlatformRailThickness,
                     cfg::kRobotPlatformRailHeight,
                     cfg::kRobotPlatformDepth},
                    cfg::kRobotSteelMetersPerRepeat);
    drawTexturedBox({0.0f, railY, railZ},
                    {cfg::kRobotPlatformWidth,
                     cfg::kRobotPlatformRailHeight,
                     cfg::kRobotPlatformRailThickness},
                    cfg::kRobotSteelMetersPerRepeat);

    // Two forks project from the front of the platform.
    const float forkY = platformY + cfg::kRobotForkYOffset +
                        0.5f * cfg::kRobotForkHeight;
    const float forkZ = 0.5f * cfg::kRobotPlatformDepth +
                        0.5f * cfg::kRobotForkLength;
    drawTexturedBox({cfg::kRobotForkX, forkY, forkZ},
                    {cfg::kRobotForkWidth,
                     cfg::kRobotForkHeight,
                     cfg::kRobotForkLength},
                    cfg::kRobotSteelMetersPerRepeat);
    drawTexturedBox({-cfg::kRobotForkX, forkY, forkZ},
                    {cfg::kRobotForkWidth,
                     cfg::kRobotForkHeight,
                     cfg::kRobotForkLength},
                    cfg::kRobotSteelMetersPerRepeat);

    glColor3f(1.0f, 1.0f, 1.0f);
    textures.unbind();
}

void drawCarriedBox(const Robot& robot, const TextureManager& textures) {
    if (!robot.carrying) {
        return;
    }

    const float platformY = clampf(robot.liftHeight, cfg::kRobotLiftMin, cfg::kRobotLiftMax);

    textures.bind(getBoxTextureId(robot.carriedVariant));
    glColor3f(1.0f, 1.0f, 1.0f);
    drawTexturedBox({0.0f,
                     platformY + cfg::kRobotCarriedBoxYOffset +
                         0.5f * cfg::kBoxSize[1],
                     cfg::kRobotCarriedBoxZ},
                    {cfg::kBoxSize[0], cfg::kBoxSize[1], cfg::kBoxSize[2]},
                    cfg::kPropMetersPerRepeat);
    textures.unbind();
}

// Low-poly emissive dome. Culling is disabled because the beacon is a small
// closed shell and the dome's top ring collapses to a point.
void drawDome(const Vec3& baseCenter, float radius, float height,
              int rings, int segments) {
    const int ringCount = std::max(1, rings);
    const int segmentCount = std::max(3, segments);

    for (int ring = 0; ring < ringCount; ++ring) {
        const float phi0 = 0.5f * kPi * static_cast<float>(ring) /
                           static_cast<float>(ringCount);
        const float phi1 = 0.5f * kPi * static_cast<float>(ring + 1) /
                           static_cast<float>(ringCount);
        const float r0 = radius * std::cos(phi0);
        const float r1 = radius * std::cos(phi1);
        const float y0 = height * std::sin(phi0);
        const float y1 = height * std::sin(phi1);

        glBegin(GL_QUAD_STRIP);
        for (int segment = 0; segment <= segmentCount; ++segment) {
            const float angle = 2.0f * kPi * static_cast<float>(segment) /
                                static_cast<float>(segmentCount);
            const float ca = std::cos(angle);
            const float sa = std::sin(angle);

            glNormal3f(ca * std::cos(phi0), std::sin(phi0), sa * std::cos(phi0));
            glVertex3f(baseCenter.x + r0 * ca,
                       baseCenter.y + y0,
                       baseCenter.z + r0 * sa);
            glNormal3f(ca * std::cos(phi1), std::sin(phi1), sa * std::cos(phi1));
            glVertex3f(baseCenter.x + r1 * ca,
                       baseCenter.y + y1,
                       baseCenter.z + r1 * sa);
        }
        glEnd();
    }
}

void drawBeacon(const Robot& robot, const TextureManager& textures) {
    const float platformY = clampf(robot.liftHeight, cfg::kRobotLiftMin, cfg::kRobotLiftMax);

    textures.bind(TextureId::RackSteel);
    glColor3fv(cfg::kRobotDarkSteelColor);
    drawTexturedBox({0.0f,
                     platformY + 0.5f * cfg::kRobotBeaconBaseHeight,
                     cfg::kRobotBeaconZ},
                    {cfg::kRobotBeaconBaseSize,
                     cfg::kRobotBeaconBaseHeight,
                     cfg::kRobotBeaconBaseSize},
                    cfg::kRobotSteelMetersPerRepeat);
    textures.unbind();

    const float domeBaseY = platformY + cfg::kRobotBeaconBaseHeight;

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    const float* beaconColor = cfg::kRobotBeaconColor;
    float rushColor[3] = {0.0f, 0.95f, 1.0f};
    if (robot.state == RobotState::Broken || robot.battery < cfg::kRobotLowBatteryThreshold) {
        beaconColor = cfg::kRobotBeaconRedColor;
    } else if (robot.state == RobotState::Charging) {
        beaconColor = cfg::kRobotBeaconGreenColor;
    } else if (robot.isRush) {
        if (std::sin(robot.beaconAngle * 2.0f) > 0.0f) {
            rushColor[0] = 0.0f; rushColor[1] = 0.95f; rushColor[2] = 1.0f;
        } else {
            rushColor[0] = 1.0f; rushColor[1] = 0.15f; rushColor[2] = 0.95f;
        }
        beaconColor = rushColor;
    }
    glColor3fv(beaconColor);
    drawDome({0.0f, domeBaseY, cfg::kRobotBeaconZ},
             cfg::kRobotBeaconRadius,
             cfg::kRobotBeaconDomeHeight,
             cfg::kRobotBeaconRings,
             cfg::kRobotBeaconSegments);

    // A small rotating vane makes beaconAngle visible even though the amber
    // dome itself is rotationally symmetric.
    glPushMatrix();
    glTranslatef(0.0f, domeBaseY + 0.02f, cfg::kRobotBeaconZ);
    glRotatef(radToDeg(std::fmod(robot.beaconAngle, 2.0f * kPi)), 0.0f, 1.0f, 0.0f);
    glColor3fv(cfg::kRobotBeaconVaneColor);
    drawTexturedBox({cfg::kRobotBeaconVaneOffset, 0.0f, 0.0f},
                    {cfg::kRobotBeaconVaneLength,
                     cfg::kRobotBeaconVaneHeight,
                     cfg::kRobotBeaconVaneWidth},
                    1.0f);
    glPopMatrix();

    glEnable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 1.0f);
}

}  // namespace

void drawRobot(const Robot& robot, const TextureManager& textures, bool platformOnly) {
    glPushMatrix();
    glTranslatef(robot.pos.x, robot.pos.y, robot.pos.z);
    glRotatef(radToDeg(robot.heading), 0.0f, 1.0f, 0.0f);
    glColor3f(1.0f, 1.0f, 1.0f);

    if (platformOnly) {
        LightManager::applySteelMaterial();
        drawLift(robot, textures);
        LightManager::applyCardboardMaterial();
        drawCarriedBox(robot, textures);
        LightManager::applyDefaultMaterial();
        glColor3f(1.0f, 1.0f, 1.0f);
        textures.unbind();
        glPopMatrix();
        return;
    }

    LightManager::applySteelMaterial();
    drawWheel(robot, textures, cfg::kRobotWheelX, cfg::kRobotWheelZ);
    drawWheel(robot, textures, cfg::kRobotWheelX, -cfg::kRobotWheelZ);
    drawWheel(robot, textures, -cfg::kRobotWheelX, cfg::kRobotWheelZ);
    drawWheel(robot, textures, -cfg::kRobotWheelX, -cfg::kRobotWheelZ);

    LightManager::applyGlossyPaintMaterial();
    drawChassis(textures);
    drawWarningDecals(textures);

    LightManager::applySteelMaterial();
    drawLift(robot, textures);

    LightManager::applyCardboardMaterial();
    drawCarriedBox(robot, textures);

    drawBeacon(robot, textures);

    LightManager::applyDefaultMaterial();
    glColor3f(1.0f, 1.0f, 1.0f);
    textures.unbind();
    glPopMatrix();
}
