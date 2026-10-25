// render/hud.cpp
#include "render/hud.h"

#include <GL/freeglut.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

void drawBitmapString(float x, float y, void* font, const char* str) {
    glRasterPos2f(x, y);
    while (*str) {
        glutBitmapCharacter(font, *str);
        ++str;
    }
}

const char* robotStateName(RobotState state) {
    switch (state) {
        case RobotState::Idle:      return "Idle";
        case RobotState::ToRack:    return "ToRack";
        case RobotState::Align:     return "Align";
        case RobotState::LiftUp:    return "LiftUp";
        case RobotState::Pick:      return "Pick";
        case RobotState::LiftDown:  return "LiftDown";
        case RobotState::ToBay:     return "ToBay";
        case RobotState::Drop:      return "Drop";
        case RobotState::ToCharger: return "ToCharger";
        case RobotState::Charging:  return "Charging";
        case RobotState::ToParking: return "Parking";
        default:                    break;
    }
    return "Unknown";
}

bool isParkingCell(int x, int z) {
    for (int i = 0; i < cfg::kParkingCellCount; ++i) {
        if (cfg::kParkingCells[i][0] == x && cfg::kParkingCells[i][1] == z) {
            return true;
        }
    }
    return false;
}

}  // namespace

void Hud::renderSelectionRing(const Robot& selectedRobot, double timeSeconds) const {
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // additive glow
    glDepthMask(GL_FALSE);

    glPushMatrix();
    glTranslatef(selectedRobot.pos.x, cfg::kSelectionRingY, selectedRobot.pos.z);

    const float pulse = 0.75f + 0.25f * std::sin(static_cast<float>(timeSeconds) * 6.0f);
    const float radius = cfg::kSelectionRingRadius;

    // Glowing circle
    glLineWidth(2.5f);
    glColor4f(cfg::kSelectionRingColor[0] * pulse,
              cfg::kSelectionRingColor[1] * pulse,
              cfg::kSelectionRingColor[2] * pulse,
              0.85f);

    glBegin(GL_LINE_LOOP);
    const int segments = 32;
    for (int i = 0; i < segments; ++i) {
        const float theta = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(segments);
        glVertex3f(radius * std::cos(theta), 0.0f, radius * std::sin(theta));
    }
    glEnd();

    // 4 Corner bracket accents
    glLineWidth(2.0f);
    glColor4f(1.0f, 1.0f, 1.0f, 0.7f * pulse);
    const float bDist = radius * 1.15f;
    const float bArm = 0.20f;
    glBegin(GL_LINES);
    // +X +Z
    glVertex3f(bDist, 0.0f, bDist); glVertex3f(bDist - bArm, 0.0f, bDist);
    glVertex3f(bDist, 0.0f, bDist); glVertex3f(bDist, 0.0f, bDist - bArm);
    // -X +Z
    glVertex3f(-bDist, 0.0f, bDist); glVertex3f(-bDist + bArm, 0.0f, bDist);
    glVertex3f(-bDist, 0.0f, bDist); glVertex3f(-bDist, 0.0f, bDist - bArm);
    // +X -Z
    glVertex3f(bDist, 0.0f, -bDist); glVertex3f(bDist - bArm, 0.0f, -bDist);
    glVertex3f(bDist, 0.0f, -bDist); glVertex3f(bDist, 0.0f, -bDist + bArm);
    // -X -Z
    glVertex3f(-bDist, 0.0f, -bDist); glVertex3f(-bDist + bArm, 0.0f, -bDist);
    glVertex3f(-bDist, 0.0f, -bDist); glVertex3f(-bDist, 0.0f, -bDist + bArm);
    glEnd();

    glPopMatrix();
    glPopAttrib();
}

void Hud::renderMinimap(int screenWidth,
                        int screenHeight,
                        const Grid& grid,
                        const std::vector<Robot>& robots,
                        int selectedRobotIndex,
                        double timeSeconds) const {
    if (!minimapEnabled_) {
        return;
    }

    const int mapW = cfg::kMinimapWidth;
    const int mapH = cfg::kMinimapHeight;
    const int margin = cfg::kMinimapMargin;

    const int vx = std::max(0, screenWidth - mapW - margin);
    const int vy = std::max(0, screenHeight - mapH - margin);

    // Use glViewport + glScissor + glClear(GL_DEPTH_BUFFER_BIT)
    glPushAttrib(GL_VIEWPORT_BIT | GL_SCISSOR_BIT | GL_ENABLE_BIT |
                 GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_LINE_BIT);

    glEnable(GL_SCISSOR_TEST);
    glScissor(vx, vy, mapW, mapH);
    glViewport(vx, vy, mapW, mapH);

    glClear(GL_DEPTH_BUFFER_BIT);

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Setup 2D Orthographic Projection for warehouse floor
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(-1.5f, cfg::kWarehouseWidth + 1.5f,
            cfg::kWarehouseDepth + 1.5f, -1.5f,
            -1.0f, 1.0f);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // 1. Minimap background panel
    glColor4fv(cfg::kMinimapBgColor);
    glBegin(GL_QUADS);
    glVertex2f(-1.5f, -1.5f);
    glVertex2f(cfg::kWarehouseWidth + 1.5f, -1.5f);
    glVertex2f(cfg::kWarehouseWidth + 1.5f, cfg::kWarehouseDepth + 1.5f);
    glVertex2f(-1.5f, cfg::kWarehouseDepth + 1.5f);
    glEnd();

    // 2. Warehouse grid cells
    const float cell = grid.cellSize();
    for (int z = 0; z < grid.height(); ++z) {
        for (int x = 0; x < grid.width(); ++x) {
            const Cell type = grid.cellAt(x, z);
            const float x0 = static_cast<float>(x) * cell;
            const float z0 = static_cast<float>(z) * cell;
            const float x1 = x0 + cell;
            const float z1 = z0 + cell;

            if (type == Cell::Rack) {
                glColor4fv(cfg::kMinimapRackColor);
                glRectf(x0 + 0.08f, z0 + 0.08f, x1 - 0.08f, z1 - 0.08f);
            } else if (type == Cell::Charger) {
                glColor4fv(cfg::kMinimapChargerColor);
                glRectf(x0 + 0.12f, z0 + 0.12f, x1 - 0.12f, z1 - 0.12f);
            } else if (type == Cell::Bay) {
                glColor4fv(cfg::kMinimapBayColor);
                glRectf(x0 + 0.08f, z0 + 0.08f, x1 - 0.08f, z1 - 0.08f);
            } else if (isParkingCell(x, z)) {
                glColor4fv(cfg::kMinimapParkingColor);
                glRectf(x0 + 0.12f, z0 + 0.12f, x1 - 0.12f, z1 - 0.12f);
            } else {
                glColor4fv(cfg::kMinimapAisleColor);
                glRectf(x0 + 0.05f, z0 + 0.05f, x1 - 0.05f, z1 - 0.05f);
            }
        }
    }

    // 3. Robot planned paths as connected lines
    glLineWidth(1.8f);
    glColor4fv(cfg::kMinimapPathColor);
    for (const Robot& robot : robots) {
        if (robot.path.empty() || robot.state == RobotState::Idle) {
            continue;
        }
        glBegin(GL_LINE_STRIP);
        for (const Int2& p : robot.path) {
            const Vec3 c = grid.cellCenter(p.x, p.z);
            glVertex2f(c.x, c.z);
        }
        glEnd();
    }

    // 4. Robot icons with heading pointers
    for (std::size_t i = 0; i < robots.size(); ++i) {
        const Robot& robot = robots[i];
        const float rx = robot.pos.x;
        const float rz = robot.pos.z;
        const float rSize = 0.52f;

        const float* col = cfg::kMinimapRobotIdle;
        switch (robot.state) {
            case RobotState::Idle:
                col = cfg::kMinimapRobotIdle;
                break;
            case RobotState::ToRack:
            case RobotState::ToBay:
            case RobotState::ToCharger:
            case RobotState::ToParking:
                col = cfg::kMinimapRobotMove;
                break;
            case RobotState::Align:
            case RobotState::LiftUp:
            case RobotState::Pick:
            case RobotState::LiftDown:
            case RobotState::Drop:
                col = cfg::kMinimapRobotAction;
                break;
            case RobotState::Charging:
                col = cfg::kMinimapChargerColor;
                break;
            default:
                break;
        }
        if (robot.carrying) {
            col = cfg::kMinimapRobotCarry;
        }
        if (robot.waitTimer > 0.4f) {
            col = cfg::kMinimapRobotWait;
        }

        glColor4fv(col);
        glRectf(rx - rSize, rz - rSize, rx + rSize, rz + rSize);

        glLineWidth(2.2f);
        glColor4f(1.0f, 1.0f, 1.0f, 0.95f);
        glBegin(GL_LINES);
        glVertex2f(rx, rz);
        glVertex2f(rx + 0.85f * std::sin(robot.heading),
                   rz + 0.85f * std::cos(robot.heading));
        glEnd();

        if (static_cast<int>(i) == selectedRobotIndex) {
            const float pulse = 0.7f + 0.3f * std::sin(static_cast<float>(timeSeconds) * 8.0f);
            glColor4f(1.0f * pulse, 0.85f * pulse, 0.15f, 1.0f);
            glLineWidth(2.5f);
            glBegin(GL_LINE_LOOP);
            glVertex2f(rx - 0.95f, rz - 0.95f);
            glVertex2f(rx + 0.95f, rz - 0.95f);
            glVertex2f(rx + 0.95f, rz + 0.95f);
            glVertex2f(rx - 0.95f, rz + 0.95f);
            glEnd();
        }
    }

    // 5. Framed border around minimap
    glLineWidth(2.0f);
    glColor4fv(cfg::kMinimapBorderColor);
    glBegin(GL_LINE_LOOP);
    glVertex2f(-1.5f, -1.5f);
    glVertex2f(cfg::kWarehouseWidth + 1.5f, -1.5f);
    glVertex2f(cfg::kWarehouseWidth + 1.5f, cfg::kWarehouseDepth + 1.5f);
    glVertex2f(-1.5f, cfg::kWarehouseDepth + 1.5f);
    glEnd();

    // 6. Title in top-left of minimap
    glColor4f(0.85f, 0.90f, 0.95f, 0.95f);
    drawBitmapString(-0.8f, 0.5f, GLUT_BITMAP_HELVETICA_10, "MINIMAP [M]");

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glPopAttrib();
}

void Hud::renderStatusHUD(int screenWidth,
                         int screenHeight,
                         const char* cameraModeName,
                         int selectedRobotIndex,
                         const std::vector<Robot>& robots,
                         bool ceilingLights,
                         bool emergencyMode) const {
    glPushAttrib(GL_VIEWPORT_BIT | GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glViewport(0, 0, screenWidth, screenHeight);

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0.0, static_cast<double>(screenWidth), 0.0, static_cast<double>(screenHeight));

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    const float barX = 14.0f;
    const float barY = static_cast<float>(screenHeight) - 82.0f;
    const float barW = 440.0f;
    const float barH = 68.0f;

    glColor4f(0.06f, 0.08f, 0.11f, 0.78f);
    glRectf(barX, barY, barX + barW, barY + barH);

    glColor4f(0.30f, 0.40f, 0.52f, 0.85f);
    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(barX, barY);
    glVertex2f(barX + barW, barY);
    glVertex2f(barX + barW, barY + barH);
    glVertex2f(barX, barY + barH);
    glEnd();

    char buf[256];
    glColor4f(0.95f, 0.96f, 0.98f, 1.0f);
    std::snprintf(buf, sizeof(buf), "Camera: %s  |  Ceiling: %s [L]",
                  cameraModeName ? cameraModeName : "Overview",
                  ceilingLights ? "ON" : "OFF");
    drawBitmapString(barX + 12.0f, barY + 46.0f, GLUT_BITMAP_HELVETICA_12, buf);

    if (selectedRobotIndex >= 0 && selectedRobotIndex < static_cast<int>(robots.size())) {
        const Robot& r = robots[selectedRobotIndex];
        const int batt = static_cast<int>(r.battery * 100.0f);
        std::snprintf(buf, sizeof(buf), "Selected: Robot #%d [TAB]  |  State: %s  |  Batt: %d%%  |  Task: %s",
                      r.id,
                      robotStateName(r.state),
                      batt,
                      r.carrying ? "CARRY" : (r.taskId >= 0 ? "PICK" : "NONE"));
        glColor4f(0.98f, 0.85f, 0.35f, 1.0f);
        drawBitmapString(barX + 12.0f, barY + 26.0f, GLUT_BITMAP_HELVETICA_12, buf);
    }

    if (emergencyMode) {
        glColor4f(1.0f, 0.25f, 0.25f, 1.0f);
        drawBitmapString(barX + 12.0f, barY + 8.0f, GLUT_BITMAP_HELVETICA_12,
                         "*** EMERGENCY MODE ACTIVE *** [E: Resume normal]");
    } else {
        glColor4f(0.65f, 0.72f, 0.80f, 0.90f);
        drawBitmapString(barX + 12.0f, barY + 8.0f, GLUT_BITMAP_HELVETICA_10,
                         "Keys: 1-5 Cam | TAB Sel | E Emerg | L Lights | M Minimap | O Orders");
    }

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glPopAttrib();
}

void Hud::renderHelpOverlay(int screenWidth, int screenHeight) const {
    if (!helpEnabled_) {
        return;
    }

    glPushAttrib(GL_VIEWPORT_BIT | GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glViewport(0, 0, screenWidth, screenHeight);

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0.0, static_cast<double>(screenWidth), 0.0, static_cast<double>(screenHeight));

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // Semi-transparent backdrop over entire screen
    glColor4f(0.0f, 0.0f, 0.0f, 0.45f);
    glRectf(0.0f, 0.0f, static_cast<float>(screenWidth), static_cast<float>(screenHeight));

    // Centered modal box
    const float boxW = std::min(760.0f, static_cast<float>(screenWidth) - 40.0f);
    const float boxH = std::min(480.0f, static_cast<float>(screenHeight) - 40.0f);
    const float boxX = 0.5f * (static_cast<float>(screenWidth) - boxW);
    const float boxY = 0.5f * (static_cast<float>(screenHeight) - boxH);

    // Box body
    glColor4f(0.05f, 0.07f, 0.10f, 0.94f);
    glRectf(boxX, boxY, boxX + boxW, boxY + boxH);

    // Border
    glColor4f(0.25f, 0.55f, 0.85f, 0.90f);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(boxX, boxY);
    glVertex2f(boxX + boxW, boxY);
    glVertex2f(boxX + boxW, boxY + boxH);
    glVertex2f(boxX, boxY + boxH);
    glEnd();

    // Accent corner brackets
    glColor4f(1.0f, 0.85f, 0.20f, 0.95f);
    glLineWidth(3.0f);
    const float cL = 16.0f;
    glBegin(GL_LINES);
    // BL
    glVertex2f(boxX, boxY); glVertex2f(boxX + cL, boxY);
    glVertex2f(boxX, boxY); glVertex2f(boxX, boxY + cL);
    // BR
    glVertex2f(boxX + boxW, boxY); glVertex2f(boxX + boxW - cL, boxY);
    glVertex2f(boxX + boxW, boxY); glVertex2f(boxX + boxW, boxY + cL);
    // TR
    glVertex2f(boxX + boxW, boxY + boxH); glVertex2f(boxX + boxW - cL, boxY + boxH);
    glVertex2f(boxX + boxW, boxY + boxH); glVertex2f(boxX + boxW, boxY + boxH - cL);
    // TL
    glVertex2f(boxX, boxY + boxH); glVertex2f(boxX + cL, boxY + boxH);
    glVertex2f(boxX, boxY + boxH); glVertex2f(boxX, boxY + boxH - cL);
    glEnd();

    // Title banner
    glColor4f(0.12f, 0.20f, 0.32f, 0.85f);
    glRectf(boxX + 2.0f, boxY + boxH - 44.0f, boxX + boxW - 2.0f, boxY + boxH - 2.0f);

    glColor4f(0.98f, 0.99f, 1.0f, 1.0f);
    drawBitmapString(boxX + 24.0f, boxY + boxH - 28.0f, GLUT_BITMAP_HELVETICA_18,
                     "WAREHOUSE DIGITAL TWIN - CONTROLS & SHORTCUTS [F1]");

    // Section 1: Cameras
    const float col1X = boxX + 28.0f;
    float rowY = boxY + boxH - 74.0f;
    glColor4f(0.35f, 0.80f, 1.0f, 1.0f);
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_12, "CAMERAS (1-5):");
    rowY -= 22.0f;
    glColor4f(0.85f, 0.88f, 0.92f, 1.0f);
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "1: Overview Orbit View");
    rowY -= 18.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "2: Robot First-Person POV");
    rowY -= 18.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "3: Chase Spring-Damper View");
    rowY -= 18.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "4: Free-Fly 6DOF Camera");
    rowY -= 18.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "5: Cinematic Spline Flythrough");
    rowY -= 24.0f;
    glColor4f(0.35f, 0.80f, 1.0f, 1.0f);
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_12, "NAVIGATION & MOUSE:");
    rowY -= 20.0f;
    glColor4f(0.85f, 0.88f, 0.92f, 1.0f);
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "Left-Drag: Orbit / Look");
    rowY -= 18.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "Mouse Wheel: Zoom / Distance");
    rowY -= 18.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "W A S D: Move (Free-Fly)");
    rowY -= 18.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "Q / E: Down / Up (Free-Fly)");
    rowY -= 18.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "Shift: Fast Move (Free-Fly)");

    // Section 2: Fleet & Interaction
    const float col2X = boxX + 270.0f;
    rowY = boxY + boxH - 74.0f;
    glColor4f(1.0f, 0.80f, 0.25f, 1.0f);
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_12, "INTERACTION & SELECTION:");
    rowY -= 22.0f;
    glColor4f(0.85f, 0.88f, 0.92f, 1.0f);
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "Left-Click Slot: Dispatch Pick");
    rowY -= 18.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "Hover Slot: Highlight Rack Cell");
    rowY -= 18.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "Left-Click Bot: Select Robot");
    rowY -= 18.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "TAB / Shift+TAB: Cycle Selection");
    rowY -= 18.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "Right-Click: Context Menu");
    rowY -= 24.0f;
    glColor4f(1.0f, 0.80f, 0.25f, 1.0f);
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_12, "FLEET & ORDER CONTROL:");
    rowY -= 20.0f;
    glColor4f(0.85f, 0.88f, 0.92f, 1.0f);
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "SPACE: Queue Random Pick Order");
    rowY -= 18.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "O: Toggle Automatic Orders");
    rowY -= 18.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "B: Break / Repair Selected Bot");
    rowY -= 18.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "E: Emergency Mode (Red + Siren)");

    // Section 3: Display & Audio
    const float col3X = boxX + 520.0f;
    rowY = boxY + boxH - 74.0f;
    glColor4f(0.40f, 0.92f, 0.50f, 1.0f);
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_12, "DISPLAY TOGGLES:");
    rowY -= 22.0f;
    glColor4f(0.85f, 0.88f, 0.92f, 1.0f);
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "M: Toggle Minimap Inset");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "H: Toggle Fleet Status HUD");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "T: Toggle Robot Path Polyline");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "D: Toggle Debug Grid & Axes");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "L: Toggle Ceiling Light Strips");
    rowY -= 24.0f;
    glColor4f(0.40f, 0.92f, 0.50f, 1.0f);
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_12, "AUDIO & SYSTEM:");
    rowY -= 20.0f;
    glColor4f(0.85f, 0.88f, 0.92f, 1.0f);
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "N: Mute / Unmute Audio");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, ", : Volume Down (-10%)");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, ". : Volume Up (+10%)");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "F1: Toggle Controls Help");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "F11: Fullscreen Toggle");
    rowY -= 18.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "ESC: Clean Exit Application");

    // Footer
    glColor4f(0.65f, 0.72f, 0.80f, 0.85f);
    drawBitmapString(boxX + 24.0f, boxY + 18.0f, GLUT_BITMAP_HELVETICA_10,
                     "Press [F1] or Right-Click anywhere to close this help window.");

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glPopAttrib();
}
