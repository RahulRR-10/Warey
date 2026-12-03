// render/hud.cpp
// Phase 10 & 13 Digital Twin Control-Room HUD, Dashboard and Minimap.
#include "render/hud.h"

#include <GL/freeglut.h>

#include <algorithm>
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
        case RobotState::Broken:    return "BROKEN";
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

void formatTimestamp(double seconds, char* buf, std::size_t size) {
    const int totalSec = static_cast<int>(seconds);
    const int mins = totalSec / 60;
    const int secs = totalSec % 60;
    const int tenths = static_cast<int>((seconds - static_cast<double>(totalSec)) * 10.0);
    std::snprintf(buf, size, "%02d:%02d.%d", mins, secs, tenths);
}

}  // namespace

Hud::Hud() {
    addEvent(0.0, EventSeverity::Info, "DIGITAL TWIN supervisor initialized");
    addEvent(0.0, EventSeverity::Success, "Fleet online: 6 shuttle robots ready");
    addEvent(0.0, EventSeverity::Info, "AS/RS grid storage active: 240 inventory slots");
}

void Hud::addEvent(double simTime, EventSeverity severity, const char* text) {
    if (text == nullptr || *text == '\0') {
        return;
    }
    EventLogEntry entry;
    entry.timestamp = simTime;
    entry.severity = severity;
    std::strncpy(entry.text, text, sizeof(entry.text) - 1);
    entry.text[sizeof(entry.text) - 1] = '\0';

    eventLog_.push_back(entry);
    while (eventLog_.size() > static_cast<std::size_t>(cfg::kHudEventLogCapacity)) {
        eventLog_.pop_front();
    }
}

void Hud::renderPanelBox(float x, float y, float w, float h,
                         const float bg[4], const float border[4]) const {
    // Background fill
    glColor4fv(bg);
    glRectf(x, y, x + w, y + h);

    // Frame border
    glColor4fv(border);
    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();

    // Accent corner ticks (industrial digital-twin aesthetic)
    const float tick = 6.0f;
    glColor4f(border[0] * 1.3f, border[1] * 1.3f, border[2] * 1.3f, 1.0f);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    // Bottom-left
    glVertex2f(x, y); glVertex2f(x + tick, y);
    glVertex2f(x, y); glVertex2f(x, y + tick);
    // Bottom-right
    glVertex2f(x + w, y); glVertex2f(x + w - tick, y);
    glVertex2f(x + w, y); glVertex2f(x + w, y + tick);
    // Top-right
    glVertex2f(x + w, y + h); glVertex2f(x + w - tick, y + h);
    glVertex2f(x + w, y + h); glVertex2f(x + w, y + h - tick);
    // Top-left
    glVertex2f(x, y + h); glVertex2f(x + tick, y + h);
    glVertex2f(x, y + h); glVertex2f(x, y + h - tick);
    glEnd();
}

void Hud::renderProgressBar(float x, float y, float w, float h,
                            float fraction, const float color[4]) const {
    fraction = std::max(0.0f, std::min(1.0f, fraction));

    // Dark track
    glColor4f(0.10f, 0.13f, 0.18f, 0.85f);
    glRectf(x, y, x + w, y + h);

    // Filled portion
    if (fraction > 0.005f) {
        glColor4fv(color);
        glRectf(x, y, x + w * fraction, y + h);
    }

    // Border
    glColor4f(0.30f, 0.40f, 0.55f, 0.70f);
    glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void Hud::renderThroughputGraph(float x, float y, float w, float h,
                               const Stats& stats, double simTime) const {
    // Dark glass backing
    glColor4f(0.04f, 0.06f, 0.09f, 0.90f);
    glRectf(x, y, x + w, y + h);

    // Frame
    glColor4f(0.18f, 0.30f, 0.44f, 0.85f);
    glLineWidth(1.2f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();

    // Subtle grid lines (25%, 50%, 75%)
    glColor4f(0.15f, 0.22f, 0.32f, 0.45f);
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    glVertex2f(x, y + h * 0.25f); glVertex2f(x + w, y + h * 0.25f);
    glVertex2f(x, y + h * 0.50f); glVertex2f(x + w, y + h * 0.50f);
    glVertex2f(x, y + h * 0.75f); glVertex2f(x + w, y + h * 0.75f);
    glVertex2f(x + w * 0.50f, y); glVertex2f(x + w * 0.50f, y + h);
    glEnd();

    const auto& samples = stats.throughputSamples();
    float maxOpm = 10.0f;
    for (const auto& s : samples) {
        if (s.ordersPerMin > maxOpm) {
            maxOpm = s.ordersPerMin;
        }
    }
    maxOpm = std::ceil(maxOpm / 5.0f) * 5.0f; // Round up to multiple of 5

    const float timeWindow = cfg::kHudGraphWindowSeconds;
    const float tEnd = static_cast<float>(simTime);
    const float tStart = tEnd - timeWindow;

    // Draw graph line strip and filled gradient area
    if (samples.size() >= 2) {
        // Shaded fill under curve
        glBegin(GL_TRIANGLE_STRIP);
        for (const auto& s : samples) {
            const float normX = std::max(0.0f, std::min(1.0f, (s.time - tStart) / timeWindow));
            const float normY = std::max(0.0f, std::min(1.0f, s.ordersPerMin / maxOpm));
            const float px = x + normX * w;
            const float py = y + normY * (h - 6.0f) + 2.0f;

            glColor4f(0.15f, 0.65f, 0.95f, 0.30f * normY);
            glVertex2f(px, py);
            glColor4f(0.05f, 0.20f, 0.40f, 0.05f);
            glVertex2f(px, y + 1.0f);
        }
        glEnd();

        // Neon bright top line strip
        glLineWidth(2.2f);
        glColor4fv(cfg::kHudAccentCyan);
        glBegin(GL_LINE_STRIP);
        for (const auto& s : samples) {
            const float normX = std::max(0.0f, std::min(1.0f, (s.time - tStart) / timeWindow));
            const float normY = std::max(0.0f, std::min(1.0f, s.ordersPerMin / maxOpm));
            glVertex2f(x + normX * w, y + normY * (h - 6.0f) + 2.0f);
        }
        glEnd();
    }

    // Graph labels
    char buf[64];
    glColor4f(0.65f, 0.72f, 0.80f, 0.85f);
    std::snprintf(buf, sizeof(buf), "%.0f opm", maxOpm);
    drawBitmapString(x + 6.0f, y + h - 11.0f, GLUT_BITMAP_HELVETICA_10, buf);
    drawBitmapString(x + 6.0f, y + 4.0f, GLUT_BITMAP_HELVETICA_10, "0");

    std::snprintf(buf, sizeof(buf), "NOW: %.1f/min", stats.ordersPerMinute(simTime));
    glColor4fv(cfg::kHudAccentCyan);
    drawBitmapString(x + w - 85.0f, y + h - 11.0f, GLUT_BITMAP_HELVETICA_10, buf);
}

void Hud::renderOrdersBoard(float x, float y, float w, float h,
                           const TaskQueue& tasks, double simTime) const {
    (void)simTime;
    renderPanelBox(x, y, w, h, cfg::kHudPanelBg, cfg::kHudPanelBorder);

    glColor4fv(cfg::kHudAccentGold);
    drawBitmapString(x + 14.0f, y + h - 18.0f, GLUT_BITMAP_HELVETICA_10, "LIVE ORDERS MANIFEST");

    glColor4fv(cfg::kHudTextMuted);
    drawBitmapString(x + w - 96.0f, y + h - 18.0f, GLUT_BITMAP_HELVETICA_10, "[R/I/K/U/Spc]");

    const auto& allTasks = tasks.tasks();
    std::vector<const Task*> displayTasks;
    for (int i = static_cast<int>(allTasks.size()) - 1; i >= 0 && displayTasks.size() < 3; --i) {
        if (allTasks[i].status == TaskStatus::Assigned ||
            allTasks[i].status == TaskStatus::Picked ||
            allTasks[i].status == TaskStatus::Pending) {
            displayTasks.push_back(&allTasks[i]);
        }
    }

    if (displayTasks.empty()) {
        glColor4fv(cfg::kHudTextMuted);
        drawBitmapString(x + 14.0f, y + h - 45.0f, GLUT_BITMAP_HELVETICA_10, "Queue empty - All orders fulfilled.");
        drawBitmapString(x + 14.0f, y + h - 65.0f, GLUT_BITMAP_HELVETICA_10, "Press [R] for VIP Rush Order");
        drawBitmapString(x + 14.0f, y + h - 83.0f, GLUT_BITMAP_HELVETICA_10, "Press [I] for Inbound Restock");
        drawBitmapString(x + 14.0f, y + h - 101.0f, GLUT_BITMAP_HELVETICA_10, "Press [K] for Multi-Item Kit");
        drawBitmapString(x + 14.0f, y + h - 119.0f, GLUT_BITMAP_HELVETICA_10, "Press [U] to Dispatch Truck");
        return;
    }

    float itemY = y + h - 38.0f;
    char buf[128];
    for (const Task* t : displayTasks) {
        const float* tagColor = cfg::kHudAccentCyan;
        const char* tag = "[PICK]";
        if (t->isRush) {
            tagColor = cfg::kHudAlertRed;
            tag = "[RUSH]";
        } else if (t->isInbound) {
            tagColor = cfg::kHudLiveEmerald;
            tag = "[RESTOCK]";
        } else if (t->type == TaskType::BatchPick) {
            tagColor = cfg::kHudAccentGold;
            tag = "[BATCH]";
        }

        glColor4fv(tagColor);
        std::snprintf(buf, sizeof(buf), "%s #%d", tag, t->id);
        drawBitmapString(x + 14.0f, itemY, GLUT_BITMAP_HELVETICA_10, buf);

        glColor4fv(cfg::kHudTextNormal);
        std::snprintf(buf, sizeof(buf), ": %.17s", t->skuName[0] ? t->skuName : "Standard Box");
        drawBitmapString(x + 72.0f, itemY, GLUT_BITMAP_HELVETICA_10, buf);

        itemY -= 14.0f;
        if (t->status == TaskStatus::Assigned || t->status == TaskStatus::Picked) {
            std::snprintf(buf, sizeof(buf), "-> Bot #%d (%s) | %s",
                          t->robotId,
                          t->status == TaskStatus::Picked ? "Picked" : "Moving",
                          t->customerName[0] ? t->customerName : "OmniRetail");
            glColor4fv(cfg::kHudLiveEmerald);
        } else {
            std::snprintf(buf, sizeof(buf), "-> PENDING (Awaiting Shuttle)");
            glColor4fv(cfg::kHudTextMuted);
        }
        drawBitmapString(x + 18.0f, itemY, GLUT_BITMAP_HELVETICA_10, buf);

        itemY -= 19.0f;
    }
}

void Hud::renderRushBanner(int screenWidth, int screenHeight,
                          double simTime, const TaskQueue& tasks) const {
    const Task* rush = tasks.activeRushTask();
    if (rush == nullptr) {
        return;
    }

    const float bannerW = 460.0f;
    const float bannerH = 38.0f;
    const float bannerX = 0.5f * (static_cast<float>(screenWidth) - bannerW);
    const float bannerY = static_cast<float>(screenHeight) - 16.0f - bannerH;

    const double elapsed = simTime - rush->createdAt;
    const double remaining = std::max(0.0, static_cast<double>(rush->slaSeconds) - elapsed);
    const float fraction = static_cast<float>(remaining / static_cast<double>(rush->slaSeconds));

    const float warnPulse = 0.70f + 0.30f * std::sin(static_cast<float>(simTime) * 12.0f);
    const float bg[4] = {0.20f * warnPulse, 0.04f, 0.22f * warnPulse, 0.90f};
    const float border[4] = {1.0f * warnPulse, 0.85f * warnPulse, 0.15f, 1.0f};

    renderPanelBox(bannerX, bannerY, bannerW, bannerH, bg, border);

    char buf[128];
    std::snprintf(buf, sizeof(buf), "⚡ VIP 1-HR RUSH ORDER #%d | SLA: %.1fs | Shuttle #%d %s",
                  rush->id, remaining, rush->robotId,
                  (rush->status == TaskStatus::Picked ? "[CARRIED]" : (rush->status == TaskStatus::Assigned ? "[EN ROUTE]" : "[PENDING]")));

    glColor4fv(cfg::kHudAccentGold);
    drawBitmapString(bannerX + 16.0f, bannerY + bannerH - 18.0f, GLUT_BITMAP_HELVETICA_12, buf);

    const float* barColor = (remaining > 12.0) ? cfg::kHudLiveEmerald
                         : (remaining > 5.0)  ? cfg::kHudAccentGold
                         : cfg::kHudAlertRed;
    renderProgressBar(bannerX + 16.0f, bannerY + 6.0f, bannerW - 32.0f, 6.0f, fraction, barColor);
}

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

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(-1.5f, cfg::kWarehouseWidth + 1.5f,
            cfg::kWarehouseDepth + 1.5f, -1.5f,
            -1.0f, 1.0f);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // 1. Minimap background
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

    // 3. Robot paths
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
        if (robot.state == RobotState::Broken) {
            col = cfg::kMinimapRobotWait;
        } else if (robot.carrying) {
            col = cfg::kMinimapRobotCarry;
        } else {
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

    // 5. Border
    glLineWidth(2.0f);
    glColor4fv(cfg::kMinimapBorderColor);
    glBegin(GL_LINE_LOOP);
    glVertex2f(-1.5f, -1.5f);
    glVertex2f(cfg::kWarehouseWidth + 1.5f, -1.5f);
    glVertex2f(cfg::kWarehouseWidth + 1.5f, cfg::kWarehouseDepth + 1.5f);
    glVertex2f(-1.5f, cfg::kWarehouseDepth + 1.5f);
    glEnd();

    // 6. Title
    glColor4f(0.85f, 0.90f, 0.95f, 0.95f);
    drawBitmapString(-0.8f, 0.5f, GLUT_BITMAP_HELVETICA_10, "AS/RS 2D SCHEMATIC [M]");

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glPopAttrib();
}

void Hud::renderDashboard(int screenWidth,
                         int screenHeight,
                         double simTime,
                         double fps,
                         const char* cameraModeName,
                         int selectedRobotIndex,
                         const std::vector<Robot>& robots,
                         const Grid& grid,
                         const TaskQueue& tasks,
                         const Stats& stats,
                         bool ceilingLights,
                         bool emergencyMode,
                         bool autoOrders,
                         bool shadowsEnabled,
                         bool fogEnabled,
                         float simSpeed,
                         bool simPaused) const {
    if (!hudEnabled_) {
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

    char buf[128];
    const float margin = 16.0f;

    // =========================================================================
    // 1. TOP-LEFT PANEL: DIGITAL TWIN - LIVE STATUS
    // =========================================================================
    const float panelW = 270.0f;
    float curY = static_cast<float>(screenHeight) - margin;

    const float statusH = 92.0f;
    curY -= statusH;
    renderPanelBox(margin, curY, panelW, statusH, cfg::kHudPanelBg, cfg::kHudPanelBorder);

    // "LIVE" indicator beacon (pulsing green dot)
    const float pulse = 0.65f + 0.35f * std::sin(static_cast<float>(simTime) * 5.0f);
    glColor4f(cfg::kHudLiveEmerald[0] * pulse,
              cfg::kHudLiveEmerald[1] * pulse,
              cfg::kHudLiveEmerald[2], 1.0f);
    glPointSize(8.0f);
    glBegin(GL_POINTS);
    glVertex2f(margin + 16.0f, curY + statusH - 18.0f);
    glEnd();

    // Title: DIGITAL TWIN - LIVE
    glColor4fv(cfg::kHudLiveEmerald);
    drawBitmapString(margin + 26.0f, curY + statusH - 22.0f, GLUT_BITMAP_HELVETICA_12, "DIGITAL TWIN - LIVE");

    // Sim time & speed
    char timeStr[32];
    formatTimestamp(simTime, timeStr, sizeof(timeStr));
    if (simPaused) {
        std::snprintf(buf, sizeof(buf), "Time: %s  |  Speed: PAUSED", timeStr);
    } else {
        std::snprintf(buf, sizeof(buf), "Time: %s  |  Speed: %.2fx", timeStr, simSpeed);
    }
    glColor4fv(cfg::kHudTextNormal);
    drawBitmapString(margin + 14.0f, curY + statusH - 42.0f, GLUT_BITMAP_HELVETICA_10, buf);

    // Mode: NORMAL or EMERGENCY
    if (emergencyMode) {
        const float emPulse = 0.7f + 0.3f * std::sin(static_cast<float>(simTime) * 10.0f);
        glColor4f(cfg::kHudAlertRed[0] * emPulse, 0.15f, 0.15f, 1.0f);
        drawBitmapString(margin + 14.0f, curY + statusH - 60.0f, GLUT_BITMAP_HELVETICA_12, "*** MODE: EMERGENCY *** [E]");
    } else {
        glColor4fv(cfg::kHudAccentCyan);
        drawBitmapString(margin + 14.0f, curY + statusH - 60.0f, GLUT_BITMAP_HELVETICA_10, "Mode: NORMAL OPERATIONS [E]");
    }

    // Camera, FPS, and Lighting/Effects status
    std::snprintf(buf, sizeof(buf), "%s | %.0f FPS | Lights:%s Fog:%s Shd:%s",
                  cameraModeName ? cameraModeName : "Overview",
                  fps,
                  ceilingLights ? "ON" : "OFF",
                  fogEnabled ? "ON" : "OFF",
                  shadowsEnabled ? "ON" : "OFF");
    glColor4fv(cfg::kHudTextMuted);
    drawBitmapString(margin + 14.0f, curY + statusH - 78.0f, GLUT_BITMAP_HELVETICA_10, buf);

    // =========================================================================
    // 2. OPERATIONS & STATS PANEL
    // =========================================================================
    curY -= 8.0f;
    const float metricsH = 120.0f;
    curY -= metricsH;
    renderPanelBox(margin, curY, panelW, metricsH, cfg::kHudPanelBg, cfg::kHudPanelBorder);

    glColor4fv(cfg::kHudAccentGold);
    drawBitmapString(margin + 14.0f, curY + metricsH - 18.0f, GLUT_BITMAP_HELVETICA_10, "OPERATIONS & METRICS");

    // Orders/min & Tasks Completed
    std::snprintf(buf, sizeof(buf), "Throughput : %.1f orders/min", stats.ordersPerMinute(simTime));
    glColor4fv(cfg::kHudTextNormal);
    drawBitmapString(margin + 14.0f, curY + metricsH - 36.0f, GLUT_BITMAP_HELVETICA_10, buf);

    std::snprintf(buf, sizeof(buf), "Completed  : %d orders (avg %.1fs)",
                  stats.completed(), stats.averageCompletionSeconds());
    drawBitmapString(margin + 14.0f, curY + metricsH - 52.0f, GLUT_BITMAP_HELVETICA_10, buf);

    // Robot Utilization Bar
    const float util = static_cast<float>(stats.utilization());
    std::snprintf(buf, sizeof(buf), "Fleet Util : %.0f%%", util * 100.0f);
    drawBitmapString(margin + 14.0f, curY + metricsH - 72.0f, GLUT_BITMAP_HELVETICA_10, buf);
    renderProgressBar(margin + 115.0f, curY + metricsH - 74.0f, panelW - 130.0f, 9.0f,
                      util, cfg::kHudAccentCyan);

    // Rack Occupancy Bar
    const int occupied = grid.occupiedSlotCount();
    const int totalSlots = grid.totalSlotCount();
    const float occRatio = totalSlots > 0 ? static_cast<float>(occupied) / static_cast<float>(totalSlots) : 0.0f;
    std::snprintf(buf, sizeof(buf), "Racks (%d/%d): %.0f%%", occupied, totalSlots, occRatio * 100.0f);
    drawBitmapString(margin + 14.0f, curY + metricsH - 93.0f, GLUT_BITMAP_HELVETICA_10, buf);
    renderProgressBar(margin + 115.0f, curY + metricsH - 95.0f, panelW - 130.0f, 9.0f,
                      occRatio, cfg::kHudLiveEmerald);

    // Active & Pending Tasks
    std::snprintf(buf, sizeof(buf), "Orders Queue: %d active | %d pending %s",
                  tasks.activeCount(), tasks.pendingCount(),
                  autoOrders ? "[AUTO:ON]" : "[AUTO:OFF]");
    glColor4fv(cfg::kHudTextMuted);
    drawBitmapString(margin + 14.0f, curY + metricsH - 112.0f, GLUT_BITMAP_HELVETICA_10, buf);

    // =========================================================================
    // 3. ROLLING THROUGHPUT GRAPH (LAST 60s)
    // =========================================================================
    curY -= 8.0f;
    const float graphH = 72.0f;
    curY -= graphH;
    renderThroughputGraph(margin, curY, panelW, graphH, stats, simTime);

    // =========================================================================
    // 3B. LIVE ORDERS MANIFEST BOARD
    // =========================================================================
    curY -= 8.0f;
    const float boardH = 146.0f;
    curY -= boardH;
    renderOrdersBoard(margin, curY, panelW, boardH, tasks, simTime);

    // =========================================================================
    // 4. TOP-RIGHT PANEL: SELECTED ROBOT TELEMETRY
    // =========================================================================
    const float teleW = static_cast<float>(cfg::kMinimapWidth);
    const float teleH = 132.0f;
    const float teleX = static_cast<float>(screenWidth) - teleW - margin;

    // Sits directly below the minimap if enabled, else at top margin
    const float teleY = minimapEnabled_
        ? (static_cast<float>(screenHeight) - margin - static_cast<float>(cfg::kMinimapHeight) - 8.0f - teleH)
        : (static_cast<float>(screenHeight) - margin - teleH);

    renderPanelBox(teleX, teleY, teleW, teleH, cfg::kHudPanelBg, cfg::kHudPanelBorder);

    if (selectedRobotIndex >= 0 && selectedRobotIndex < static_cast<int>(robots.size())) {
        const Robot& r = robots[selectedRobotIndex];
        std::snprintf(buf, sizeof(buf), "ROBOT #%d TELEMETRY [TAB]", r.id);
        glColor4fv(cfg::kHudAccentGold);
        drawBitmapString(teleX + 14.0f, teleY + teleH - 18.0f, GLUT_BITMAP_HELVETICA_10, buf);

        // State chip
        const float* stateColor = cfg::kHudAccentCyan;
        if (r.state == RobotState::Broken) {
            stateColor = cfg::kHudAlertRed;
        } else if (r.carrying) {
            stateColor = cfg::kHudLiveEmerald;
        } else if (r.state == RobotState::Idle) {
            stateColor = cfg::kHudTextMuted;
        } else {
            stateColor = cfg::kHudAccentGold;
        }
        std::snprintf(buf, sizeof(buf), "State: %s", robotStateName(r.state));
        glColor4fv(stateColor);
        drawBitmapString(teleX + 14.0f, teleY + teleH - 34.0f, GLUT_BITMAP_HELVETICA_10, buf);

        // Battery gauge
        const int battPercent = static_cast<int>(r.battery * 100.0f);
        std::snprintf(buf, sizeof(buf), "Battery: %d%%", battPercent);
        glColor4fv(cfg::kHudTextNormal);
        drawBitmapString(teleX + teleW - 135.0f, teleY + teleH - 34.0f, GLUT_BITMAP_HELVETICA_10, buf);

        const float* battColor = (r.battery > 0.50f) ? cfg::kHudLiveEmerald
                              : (r.battery > 0.20f) ? cfg::kHudAccentGold
                              : cfg::kHudAlertRed;
        renderProgressBar(teleX + teleW - 65.0f, teleY + teleH - 36.0f, 50.0f, 9.0f,
                          r.battery, battColor);

        // Speed & Fork Height
        std::snprintf(buf, sizeof(buf), "Speed: %.2f m/s  |  Fork: %.2f m",
                      r.speed, r.liftHeight);
        glColor4fv(cfg::kHudTextNormal);
        drawBitmapString(teleX + 14.0f, teleY + teleH - 54.0f, GLUT_BITMAP_HELVETICA_10, buf);

        // Position & Heading
        const int headingDeg = static_cast<int>(radToDeg(r.heading)) % 360;
        std::snprintf(buf, sizeof(buf), "Cell: (%d,%d)  |  Pos: (%.1f, %.1f)  |  %d deg",
                      r.cell.x, r.cell.z, r.pos.x, r.pos.z, (headingDeg + 360) % 360);
        glColor4fv(cfg::kHudTextNormal);
        drawBitmapString(teleX + 14.0f, teleY + teleH - 72.0f, GLUT_BITMAP_HELVETICA_10, buf);

        // Current Task details
        if (r.taskId >= 0) {
            const Task* task = tasks.findTask(r.taskId);
            if (task != nullptr) {
                const char* typeTag = task->isRush ? "[RUSH]" : (task->isInbound ? "[RESTOCK]" : (task->type == TaskType::BatchPick ? "[BATCH]" : "[PICK]"));
                std::snprintf(buf, sizeof(buf), "%s #%d: %.16s (Var %u)",
                              typeTag, task->id, task->skuName,
                              static_cast<unsigned>(r.carriedVariant));
            } else {
                std::snprintf(buf, sizeof(buf), "Task #%d: %s (Variant %u)",
                              r.taskId,
                              r.carrying ? "Delivering -> Bay" : "Picking from Rack",
                              static_cast<unsigned>(r.carriedVariant));
            }
            glColor4fv(r.isRush ? cfg::kHudAccentGold : cfg::kHudLiveEmerald);
        } else {
            std::snprintf(buf, sizeof(buf), "Task: NONE (Standby at home %d,%d)",
                          r.homeCell.x, r.homeCell.z);
            glColor4fv(cfg::kHudTextMuted);
        }
        drawBitmapString(teleX + 14.0f, teleY + teleH - 92.0f, GLUT_BITMAP_HELVETICA_10, buf);

        // Diagnostics
        std::snprintf(buf, sizeof(buf), "Wait: %.1fs  |  Replans: %d  |  [B: Toggle Break]",
                      r.waitTimer, r.replanCount);
        glColor4fv(cfg::kHudTextMuted);
        drawBitmapString(teleX + 14.0f, teleY + teleH - 112.0f, GLUT_BITMAP_HELVETICA_10, buf);
    } else {
        glColor4fv(cfg::kHudTextMuted);
        drawBitmapString(teleX + 14.0f, teleY + teleH - 24.0f, GLUT_BITMAP_HELVETICA_10, "NO ROBOT SELECTED");
        drawBitmapString(teleX + 14.0f, teleY + teleH - 50.0f, GLUT_BITMAP_HELVETICA_10, "Click any robot or press [TAB]");
        drawBitmapString(teleX + 14.0f, teleY + teleH - 72.0f, GLUT_BITMAP_HELVETICA_10, "to inspect live telemetry.");
    }

    // =========================================================================
    // 5. BOTTOM-LEFT PANEL: SYSTEM EVENT LOG (LAST 6)
    // =========================================================================
    const float logW = 440.0f;
    const float logH = 100.0f;
    const float logX = margin;
    const float logY = margin;

    renderPanelBox(logX, logY, logW, logH, cfg::kHudPanelBg, cfg::kHudPanelBorder);

    glColor4fv(cfg::kHudAccentCyan);
    drawBitmapString(logX + 14.0f, logY + logH - 16.0f, GLUT_BITMAP_HELVETICA_10, "SYSTEM EVENT LOG (LAST 6)");

    float eventY = logY + logH - 32.0f;
    for (int i = static_cast<int>(eventLog_.size()) - 1; i >= 0 && eventY > logY + 8.0f; --i) {
        const auto& ev = eventLog_[i];
        char tBuf[32];
        formatTimestamp(ev.timestamp, tBuf, sizeof(tBuf));

        const float* col = cfg::kHudTextNormal;
        switch (ev.severity) {
            case EventSeverity::Info:    col = cfg::kHudAccentCyan; break;
            case EventSeverity::Success: col = cfg::kHudLiveEmerald; break;
            case EventSeverity::Warning: col = cfg::kHudAccentGold; break;
            case EventSeverity::Alert:   col = cfg::kHudAlertRed; break;
        }

        std::snprintf(buf, sizeof(buf), "[%s] ", tBuf);
        glColor4fv(cfg::kHudTextMuted);
        drawBitmapString(logX + 14.0f, eventY, GLUT_BITMAP_HELVETICA_10, buf);

        glColor4fv(col);
        drawBitmapString(logX + 64.0f, eventY, GLUT_BITMAP_HELVETICA_10, ev.text);

        eventY -= 14.0f;
    }

    // =========================================================================
    // 6. BOTTOM-CENTER: FLEET BAR (ONE TILE PER ROBOT)
    // =========================================================================
    const int robotCount = static_cast<int>(robots.size());
    const float availableW = static_cast<float>(screenWidth) - 480.0f;
    float tileW = 46.0f;
    float tileGap = 6.0f;
    if (robotCount * (tileW + tileGap) + 14.0f > availableW && robotCount > 0) {
        tileW = std::max(22.0f, (availableW - 14.0f) / static_cast<float>(robotCount) - 4.0f);
        tileGap = 4.0f;
    }
    const float tileH = 38.0f;
    const float fleetW = static_cast<float>(robotCount) * (tileW + tileGap) + 14.0f;
    const float fleetX = 0.5f * (static_cast<float>(screenWidth) - fleetW);
    const float fleetY = margin;

    renderPanelBox(fleetX, fleetY, fleetW, tileH + 18.0f, cfg::kHudPanelBg, cfg::kHudPanelBorder);

    glColor4fv(cfg::kHudTextMuted);
    drawBitmapString(fleetX + 12.0f, fleetY + tileH + 6.0f, GLUT_BITMAP_HELVETICA_10, "FLEET STATUS");

    for (int i = 0; i < robotCount; ++i) {
        const Robot& r = robots[i];
        const float tx = fleetX + 8.0f + static_cast<float>(i) * (tileW + tileGap);
        const float ty = fleetY + 6.0f;

        const bool isSelected = (i == selectedRobotIndex);

        // Tile fill
        if (isSelected) {
            glColor4f(0.12f, 0.22f, 0.35f, 0.95f);
        } else {
            glColor4f(0.08f, 0.11f, 0.16f, 0.85f);
        }
        glRectf(tx, ty, tx + tileW, ty + tileH);

        // Tile border (bright gold if selected)
        if (isSelected) {
            glColor4fv(cfg::kHudAccentGold);
            glLineWidth(2.2f);
        } else {
            glColor4fv(cfg::kHudPanelBorder);
            glLineWidth(1.2f);
        }
        glBegin(GL_LINE_LOOP);
        glVertex2f(tx, ty);
        glVertex2f(tx + tileW, ty);
        glVertex2f(tx + tileW, ty + tileH);
        glVertex2f(tx, ty + tileH);
        glEnd();

        // State indicator dot
        const float* dotColor = cfg::kHudTextMuted;
        if (r.state == RobotState::Broken) {
            dotColor = cfg::kHudAlertRed;
        } else if (r.carrying) {
            dotColor = cfg::kHudLiveEmerald;
        } else if (r.state == RobotState::Idle) {
            dotColor = cfg::kHudTextMuted;
        } else {
            dotColor = cfg::kHudAccentGold;
        }
        glColor4fv(dotColor);
        glPointSize(6.0f);
        glBegin(GL_POINTS);
        glVertex2f(tx + 8.0f, ty + tileH - 10.0f);
        glEnd();

        // Robot number text
        std::snprintf(buf, sizeof(buf), "R%d", r.id);
        if (isSelected) {
            glColor4fv(cfg::kHudAccentGold);
        } else {
            glColor4fv(cfg::kHudTextNormal);
        }
        drawBitmapString(tx + 16.0f, ty + tileH - 13.0f, GLUT_BITMAP_HELVETICA_10, buf);

        // Battery pip at bottom of tile
        const float* bPipCol = (r.battery > 0.5f) ? cfg::kHudLiveEmerald
                             : (r.battery > 0.2f) ? cfg::kHudAccentGold
                             : cfg::kHudAlertRed;
        renderProgressBar(tx + 4.0f, ty + 4.0f, tileW - 8.0f, 5.0f, r.battery, bPipCol);
    }

    // =========================================================================
    // 7. VIP RUSH ORDER ALERT BANNER (TOP-CENTER)
    // =========================================================================
    renderRushBanner(screenWidth, screenHeight, simTime, tasks);

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glPopAttrib();
}

int Hud::getClickedFleetBarRobot(int mouseX, int mouseY, int screenWidth, int screenHeight, int robotCount) const {
    const float margin = 16.0f;
    const float availableW = static_cast<float>(screenWidth) - 480.0f;
    float tileW = 46.0f;
    float tileGap = 6.0f;
    if (robotCount * (tileW + tileGap) + 14.0f > availableW && robotCount > 0) {
        tileW = std::max(22.0f, (availableW - 14.0f) / static_cast<float>(robotCount) - 4.0f);
        tileGap = 4.0f;
    }
    const float tileH = 38.0f;
    const float fleetW = static_cast<float>(robotCount) * (tileW + tileGap) + 14.0f;
    const float fleetX = 0.5f * (static_cast<float>(screenWidth) - fleetW);
    const float fleetY = margin;

    // Convert GLUT mouse (0 at top) to OpenGL window coords (0 at bottom)
    const float glY = static_cast<float>(screenHeight - mouseY);
    const float glX = static_cast<float>(mouseX);

    if (glY < fleetY + 6.0f || glY > fleetY + 6.0f + tileH) {
        return -1;
    }

    for (int i = 0; i < robotCount; ++i) {
        const float tx = fleetX + 8.0f + static_cast<float>(i) * (tileW + tileGap);
        if (glX >= tx && glX <= tx + tileW) {
            return i;
        }
    }
    return -1;
}

void Hud::renderStatusHUD(int screenWidth,
                         int screenHeight,
                         const char* cameraModeName,
                         int selectedRobotIndex,
                         const std::vector<Robot>& robots,
                         bool ceilingLights,
                         bool emergencyMode) const {
    // Forwarded for legacy calls
    (void)screenWidth;
    (void)screenHeight;
    (void)cameraModeName;
    (void)selectedRobotIndex;
    (void)robots;
    (void)ceilingLights;
    (void)emergencyMode;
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
    glColor4f(0.0f, 0.0f, 0.0f, 0.55f);
    glRectf(0.0f, 0.0f, static_cast<float>(screenWidth), static_cast<float>(screenHeight));

    // Centered modal box
    const float boxW = std::min(800.0f, static_cast<float>(screenWidth) - 40.0f);
    const float boxH = std::min(550.0f, static_cast<float>(screenHeight) - 30.0f);
    const float boxX = 0.5f * (static_cast<float>(screenWidth) - boxW);
    const float boxY = 0.5f * (static_cast<float>(screenHeight) - boxH);

    // Box body
    glColor4f(0.05f, 0.07f, 0.10f, 0.95f);
    glRectf(boxX, boxY, boxX + boxW, boxY + boxH);

    // Border
    glColor4fv(cfg::kHudPanelBorder);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(boxX, boxY);
    glVertex2f(boxX + boxW, boxY);
    glVertex2f(boxX + boxW, boxY + boxH);
    glVertex2f(boxX, boxY + boxH);
    glEnd();

    // Accent corner brackets
    glColor4fv(cfg::kHudAccentGold);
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
    glColor4f(0.12f, 0.20f, 0.32f, 0.90f);
    glRectf(boxX + 2.0f, boxY + boxH - 44.0f, boxX + boxW - 2.0f, boxY + boxH - 2.0f);

    glColor4f(0.98f, 0.99f, 1.0f, 1.0f);
    drawBitmapString(boxX + 24.0f, boxY + boxH - 28.0f, GLUT_BITMAP_HELVETICA_18,
                     "WAREHOUSE DIGITAL TWIN - CONTROLS & SHORTCUTS [F1]");

    // Section 1: Cameras & Navigation
    const float col1X = boxX + 28.0f;
    float rowY = boxY + boxH - 74.0f;
    glColor4fv(cfg::kHudAccentCyan);
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_12, "CAMERAS (1-5):");
    rowY -= 20.0f;
    glColor4fv(cfg::kHudTextNormal);
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "1: Overview Orbit View");
    rowY -= 17.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "2: Robot First-Person POV");
    rowY -= 17.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "3: Chase Spring-Damper View");
    rowY -= 17.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "4: Free-Fly 6DOF Camera");
    rowY -= 17.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "5: Cinematic Spline Flythrough");
    rowY -= 24.0f;
    glColor4fv(cfg::kHudAccentCyan);
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_12, "NAVIGATION & MOUSE:");
    rowY -= 20.0f;
    glColor4fv(cfg::kHudTextNormal);
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "Left-Drag: Orbit / Look");
    rowY -= 17.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "Mouse Wheel: Zoom / Distance");
    rowY -= 17.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "W A S D: Move (Free-Fly)");
    rowY -= 17.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "Q / E: Down / Up (Free-Fly)");
    rowY -= 17.0f;
    drawBitmapString(col1X, rowY, GLUT_BITMAP_HELVETICA_10, "Shift: Fast Move (Free-Fly)");

    // Section 2: Fleet & Interaction
    const float col2X = boxX + 270.0f;
    rowY = boxY + boxH - 74.0f;
    glColor4fv(cfg::kHudAccentGold);
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_12, "INTERACTION & SELECTION:");
    rowY -= 20.0f;
    glColor4fv(cfg::kHudTextNormal);
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "Left-Click Slot: Dispatch Pick");
    rowY -= 17.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "Hover Slot: Highlight Rack Cell");
    rowY -= 17.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "Left-Click Bot / Tile: Select Robot");
    rowY -= 17.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "TAB / Shift+TAB: Cycle Selection");
    rowY -= 17.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "Right-Click: Context Menu");
    rowY -= 24.0f;
    glColor4fv(cfg::kHudAccentGold);
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_12, "FLEET & SIM CONTROL:");
    rowY -= 20.0f;
    glColor4fv(cfg::kHudTextNormal);
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "SPACE: Queue Random Pick Order");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "R: VIP Rush Order (25s SLA)");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "I: Inbound Restock (Put-Away)");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "K: Multi-Item Kit Consolidation");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "U: Dispatch Delivery Truck");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "O: Toggle Automatic Orders");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "B: Break / Repair Selected Bot");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "C: Send Selected to Charger");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "+ / - : Add / Remove Robot");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "[ / ] : Sim Speed (0.25x - 8x)");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "P: Pause / Resume Simulation");
    rowY -= 15.0f;
    drawBitmapString(col2X, rowY, GLUT_BITMAP_HELVETICA_10, "E: Emergency Mode (Siren/Red)");

    // Section 3: Visuals, Effects & System
    const float col3X = boxX + 520.0f;
    rowY = boxY + boxH - 74.0f;
    glColor4fv(cfg::kHudLiveEmerald);
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_12, "EFFECTS & DISPLAY:");
    rowY -= 20.0f;
    glColor4fv(cfg::kHudTextNormal);
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "X: Toggle Planar Shadows");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "F: Toggle Atmospheric Fog");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "V: Toggle Traffic Heatmap");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "H: Toggle Digital Twin HUD");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "M: Toggle Minimap Schematic");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "T: Toggle Robot Path Polyline");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "G: Toggle Debug Grid & Axes");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "L: Toggle Ceiling Light Strips");
    rowY -= 22.0f;
    glColor4fv(cfg::kHudLiveEmerald);
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_12, "AUDIO & SYSTEM:");
    rowY -= 18.0f;
    glColor4fv(cfg::kHudTextNormal);
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "N / , / . : Mute, Vol Down/Up");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "F1: Help Modal  |  F11: Fullscreen");
    rowY -= 17.0f;
    drawBitmapString(col3X, rowY, GLUT_BITMAP_HELVETICA_10, "ESC: Clean Exit Application");

    // Footer
    glColor4fv(cfg::kHudTextMuted);
    drawBitmapString(boxX + 24.0f, boxY + 16.0f, GLUT_BITMAP_HELVETICA_10,
                     "Press [F1] or Right-Click anywhere to close this help window.");

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glPopAttrib();
}
