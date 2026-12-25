#pragma once
#include <algorithm>
#include <cmath>

#include "scene.hpp"

constexpr float kPi = 3.14159265f;

// Same pseudo-random number in [0, 1) every time for the same n.
inline float hash(int n) {
    uint32_t x = static_cast<uint32_t>(n) * 0x9E3779B1u;
    x = (x ^ (x >> 15)) * 0x85EBCA77u;
    x = (x ^ (x >> 13)) * 0xC2B2AE3Du;
    return static_cast<float>((x ^ (x >> 16)) & 0xFFFFFF) / 16777216.f;
}

inline float distToLine(float v, float cell) { return std::fabs(v - cell * std::round(v / cell)); }

inline float fract(float v) { return v - std::floor(v); }

inline float wrapAngle(float a) { return std::remainder(a, 2 * kPi); }

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 normalize(Vec3 v) { return v * (1.f / std::max(1e-6f, std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z))); }
inline Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

inline float smoothstep(float from, float to, float v) {
    const float t = std::clamp((v - from) / (to - from), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
