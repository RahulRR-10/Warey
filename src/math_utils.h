// math_utils.h
// Small, dependency-free vector helpers used by later phases. Keeping the
// maths in one header avoids pulling in GLM for a handful of operations.
#pragma once

#include <algorithm>
#include <cmath>

inline constexpr float kPi = 3.14159265358979323846f;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& other) const { return {x + other.x, y + other.y, z + other.z}; }
    Vec3 operator-(const Vec3& other) const { return {x - other.x, y - other.y, z - other.z}; }
    Vec3 operator*(float scalar) const { return {x * scalar, y * scalar, z * scalar}; }
    Vec3& operator+=(const Vec3& other) { x += other.x; y += other.y; z += other.z; return *this; }
    Vec3& operator-=(const Vec3& other) { x -= other.x; y -= other.y; z -= other.z; return *this; }
    Vec3& operator*=(float scalar) { x *= scalar; y *= scalar; z *= scalar; return *this; }
};

inline float degToRad(float degrees) { return degrees * (kPi / 180.0f); }
inline float radToDeg(float radians) { return radians * (180.0f / kPi); }

inline float clampf(float value, float low, float high) {
    return std::max(low, std::min(value, high));
}

inline float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return Vec3{
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

inline float lengthSquared(const Vec3& v) { return dot(v, v); }
inline float length(const Vec3& v) { return std::sqrt(lengthSquared(v)); }

inline Vec3 normalize(const Vec3& v) {
    const float len = length(v);
    if (len <= 1e-6f) {
        return Vec3{};
    }
    return Vec3{v.x / len, v.y / len, v.z / len};
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}
