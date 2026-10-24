// render/draw_utils.cpp
#include "render/draw_utils.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>

namespace {

constexpr float kMinMetersPerRepeat = 1.0e-3f;

float safeRepeat(float metersPerRepeat) {
    return std::max(metersPerRepeat, kMinMetersPerRepeat);
}

// p0..p3 must be counter-clockwise seen from outside. uMax/vMax are the
// physical dimensions divided by metersPerRepeat.
void emitFace(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3,
              const Vec3& normal, float uMax, float vMax) {
    glNormal3f(normal.x, normal.y, normal.z);
    glTexCoord2f(0.0f, 0.0f);
    glVertex3f(p0.x, p0.y, p0.z);
    glTexCoord2f(uMax, 0.0f);
    glVertex3f(p1.x, p1.y, p1.z);
    glTexCoord2f(uMax, vMax);
    glVertex3f(p2.x, p2.y, p2.z);
    glTexCoord2f(0.0f, vMax);
    glVertex3f(p3.x, p3.y, p3.z);
}

}  // namespace

void drawTexturedQuad(const Vec3& origin, const Vec3& uAxis, const Vec3& vAxis,
                      float metersPerRepeat, int subdivU, int subdivV) {
    const Vec3 normal = normalize(cross(uAxis, vAxis));
    if (lengthSquared(normal) < 1.0e-12f) {
        return;
    }

    const float repeat = safeRepeat(metersPerRepeat);
    const float uRepeat = length(uAxis) / repeat;
    const float vRepeat = length(vAxis) / repeat;
    const int uSteps = std::max(1, subdivU);
    const int vSteps = std::max(1, subdivV);

    glBegin(GL_QUADS);
    glNormal3f(normal.x, normal.y, normal.z);
    for (int v = 0; v < vSteps; ++v) {
        const float v0 = static_cast<float>(v) / static_cast<float>(vSteps);
        const float v1 = static_cast<float>(v + 1) / static_cast<float>(vSteps);
        for (int u = 0; u < uSteps; ++u) {
            const float u0 = static_cast<float>(u) / static_cast<float>(uSteps);
            const float u1 = static_cast<float>(u + 1) / static_cast<float>(uSteps);

            const Vec3 p00 = origin + uAxis * u0 + vAxis * v0;
            const Vec3 p10 = origin + uAxis * u1 + vAxis * v0;
            const Vec3 p11 = origin + uAxis * u1 + vAxis * v1;
            const Vec3 p01 = origin + uAxis * u0 + vAxis * v1;

            glTexCoord2f(u0 * uRepeat, v0 * vRepeat);
            glVertex3f(p00.x, p00.y, p00.z);
            glTexCoord2f(u1 * uRepeat, v0 * vRepeat);
            glVertex3f(p10.x, p10.y, p10.z);
            glTexCoord2f(u1 * uRepeat, v1 * vRepeat);
            glVertex3f(p11.x, p11.y, p11.z);
            glTexCoord2f(u0 * uRepeat, v1 * vRepeat);
            glVertex3f(p01.x, p01.y, p01.z);
        }
    }
    glEnd();
}

void drawTexturedBox(const Vec3& center, const Vec3& size, float metersPerRepeat) {
    const float repeat = safeRepeat(metersPerRepeat);
    const float hx = 0.5f * size.x;
    const float hy = 0.5f * size.y;
    const float hz = 0.5f * size.z;

    const float uX = size.x / repeat;
    const float uY = size.y / repeat;
    const float uZ = size.z / repeat;

    const Vec3 c = center;
    glBegin(GL_QUADS);

    // +X
    emitFace({c.x + hx, c.y - hy, c.z + hz},
             {c.x + hx, c.y - hy, c.z - hz},
             {c.x + hx, c.y + hy, c.z - hz},
             {c.x + hx, c.y + hy, c.z + hz},
             {1.0f, 0.0f, 0.0f}, uZ, uY);

    // -X
    emitFace({c.x - hx, c.y - hy, c.z - hz},
             {c.x - hx, c.y - hy, c.z + hz},
             {c.x - hx, c.y + hy, c.z + hz},
             {c.x - hx, c.y + hy, c.z - hz},
             {-1.0f, 0.0f, 0.0f}, uZ, uY);

    // +Y
    emitFace({c.x - hx, c.y + hy, c.z + hz},
             {c.x + hx, c.y + hy, c.z + hz},
             {c.x + hx, c.y + hy, c.z - hz},
             {c.x - hx, c.y + hy, c.z - hz},
             {0.0f, 1.0f, 0.0f}, uX, uZ);

    // -Y
    emitFace({c.x - hx, c.y - hy, c.z - hz},
             {c.x + hx, c.y - hy, c.z - hz},
             {c.x + hx, c.y - hy, c.z + hz},
             {c.x - hx, c.y - hy, c.z + hz},
             {0.0f, -1.0f, 0.0f}, uX, uZ);

    // +Z
    emitFace({c.x - hx, c.y - hy, c.z + hz},
             {c.x + hx, c.y - hy, c.z + hz},
             {c.x + hx, c.y + hy, c.z + hz},
             {c.x - hx, c.y + hy, c.z + hz},
             {0.0f, 0.0f, 1.0f}, uX, uY);

    // -Z
    emitFace({c.x + hx, c.y - hy, c.z - hz},
             {c.x - hx, c.y - hy, c.z - hz},
             {c.x - hx, c.y + hy, c.z - hz},
             {c.x + hx, c.y + hy, c.z - hz},
             {0.0f, 0.0f, -1.0f}, uX, uY);

    glEnd();
}

void drawTexturedCylinder(const Vec3& baseCenter, float radius, float height,
                          int segments, float metersPerRepeat) {
    const int count = std::max(3, segments);
    const float repeat = safeRepeat(metersPerRepeat);
    const float circumference = 2.0f * kPi * radius;
    const float uMax = circumference / repeat;
    const float vMax = height / repeat;
    const float capU = (2.0f * radius) / repeat;

    // Side wall: smooth radial normals.
    glBegin(GL_QUADS);
    for (int i = 0; i < count; ++i) {
        const float a0 = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(count);
        const float a1 = 2.0f * kPi * static_cast<float>(i + 1) / static_cast<float>(count);
        const float u0 = uMax * static_cast<float>(i) / static_cast<float>(count);
        const float u1 = uMax * static_cast<float>(i + 1) / static_cast<float>(count);

        const Vec3 b0{baseCenter.x + radius * std::cos(a0), baseCenter.y,
                      baseCenter.z + radius * std::sin(a0)};
        const Vec3 b1{baseCenter.x + radius * std::cos(a1), baseCenter.y,
                      baseCenter.z + radius * std::sin(a1)};
        const Vec3 t0{b0.x, baseCenter.y + height, b0.z};
        const Vec3 t1{b1.x, baseCenter.y + height, b1.z};

        glNormal3f(std::cos(a0), 0.0f, std::sin(a0));
        glTexCoord2f(u0, 0.0f);
        glVertex3f(b0.x, b0.y, b0.z);
        glTexCoord2f(u0, vMax);
        glVertex3f(t0.x, t0.y, t0.z);

        glNormal3f(std::cos(a1), 0.0f, std::sin(a1));
        glTexCoord2f(u1, vMax);
        glVertex3f(t1.x, t1.y, t1.z);
        glTexCoord2f(u1, 0.0f);
        glVertex3f(b1.x, b1.y, b1.z);
    }
    glEnd();

    // Top cap: decreasing angle gives +Y winding.
    glBegin(GL_TRIANGLE_FAN);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glTexCoord2f(0.5f * capU, 0.5f * capU);
    glVertex3f(baseCenter.x, baseCenter.y + height, baseCenter.z);
    for (int i = 0; i <= count; ++i) {
        const float a = -2.0f * kPi * static_cast<float>(i) / static_cast<float>(count);
        const float x = radius * std::cos(a);
        const float z = radius * std::sin(a);
        glTexCoord2f((x + radius) / repeat, (z + radius) / repeat);
        glVertex3f(baseCenter.x + x, baseCenter.y + height, baseCenter.z + z);
    }
    glEnd();

    // Bottom cap: increasing angle gives -Y winding.
    glBegin(GL_TRIANGLE_FAN);
    glNormal3f(0.0f, -1.0f, 0.0f);
    glTexCoord2f(0.5f * capU, 0.5f * capU);
    glVertex3f(baseCenter.x, baseCenter.y, baseCenter.z);
    for (int i = 0; i <= count; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(count);
        const float x = radius * std::cos(a);
        const float z = radius * std::sin(a);
        glTexCoord2f((x + radius) / repeat, (z + radius) / repeat);
        glVertex3f(baseCenter.x + x, baseCenter.y, baseCenter.z + z);
    }
    glEnd();
}
