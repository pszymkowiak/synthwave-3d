#include <array>

#include "parts.hpp"

// A flock of gulls crosses in front of the sun every now and then.
void drawBirds(const Rasterizer& ras) {
    const float cross = std::fmod(ras.time + 34, 44) / 24;
    if (cross > 1) return;
    for (int i = -3; i <= 3; i++) {
        const float rank = static_cast<float>(std::abs(i));
        const Vec3 p{ras.cam.x + std::lerp(-160.f, 210.f, cross) - rank * 13 - i * 2.f,
                     52 + i * 5.5f + 2 * std::sin(ras.time * 0.8f + i), ras.cam.z + 170 + i * 6.f};
        const float flap = std::sin(ras.time * 6.5f + i * 1.3f);
        for (const float side : {-1.f, 1.f}) {
            const Vec3 elbow = p + Vec3{side * 3.2f, 1.2f + 1.6f * flap, 0}, tip = p + Vec3{side * 6.5f, 0.2f + 2.6f * flap, 0};
            const Vec3 chord{0, -1.5f, 0};
            ras.quad({p}, {elbow}, {elbow + chord}, {p + chord}, Material::Black);
            ras.triangle({elbow}, {tip}, {elbow + chord}, Material::Black);
        }
    }
}

namespace {

void drawDolphin(const Rasterizer& ras, float progress, Vec3 center, float heading, int seed) {
    constexpr float kLeap = 17, kPeak = 9.5f, kBody = 0.3f;  // length, height, and share of the arc filled by the body
    const auto arc = [&](float q) {
        return center + Vec3{heading * (q - 0.5f) * kLeap, 4 * kPeak * q * (1 - q) - 1.8f, (q - 0.5f) * 4};
    };
    if (progress > -kBody && progress < 1 + kBody) {
        constexpr std::array<float, 9> kRadius = {0.14f, 0.36f, 0.85f, 1.08f, 1.1f, 0.92f, 0.66f, 0.4f, 0.22f};
        constexpr int kSides = 8;
        const auto frame = [&](float s, Vec3& along, Vec3& up, Vec3& side) {
            const float q = progress + (0.5f - s) * kBody;
            along = normalize(arc(q + 0.01f) - arc(q - 0.01f));
            side = normalize(cross({0, 1, 0}, along));
            up = cross(along, side);
            return arc(q);
        };
        Vec3 along, up, side;
        const auto skin = [&](size_t i, int k) {
            const Vec3 p = frame(static_cast<float>(i) / (kRadius.size() - 1), along, up, side);
            const float a = 2 * kPi * k / kSides;
            const Vec3 normal = up * std::cos(a) + side * std::sin(a);
            return Vertex{p + normal * kRadius[i], lightOn(normal), 0, 0};
        };
        for (size_t i = 0; i + 1 < kRadius.size(); i++)
            for (int k = 0; k < kSides; k++)
                ras.quad(skin(i, k), skin(i + 1, k), skin(i + 1, k + 1), skin(i, k + 1), Material::Dolphin);
        const auto fin = [&](Vec3 a, Vec3 b, Vec3 c) {
            const float light = 0.5f * ras.thinLight(a, normalize(cross(b - a, c - a)));
            ras.triangle({a, light}, {b, light}, {c, light}, Material::Dolphin);
        };
        Vec3 p = frame(0.48f, along, up, side);
        fin(p + along * 0.8f + up * 0.7f, p - along * 1.1f + up * 0.6f, p - along * 1.0f + up * 2.2f);
        p = frame(0.3f, along, up, side);
        for (const float s : {-1.f, 1.f}) fin(p + side * (0.6f * s), p - along * 0.9f + side * (0.5f * s), p - along * 1.3f - up * 1.2f + side * (1.8f * s));
        p = frame(0.98f, along, up, side);
        for (const float s : {-1.f, 1.f}) fin(p + along * 0.4f, p - along * 0.5f, p - along * 1.5f + side * (1.7f * s) + up * (0.7f * s));
    }
    // Splashes where it leaves and enters the water.
    for (const float at : {0.05f, 0.95f}) {
        const float t = (progress - at) * 1.9f;
        if (t < 0 || t > 1) continue;
        const Vec3 foot = arc(at);
        for (int i = 0; i < 16; i++) {
            const float a = 2 * kPi * hash(seed + i), spread = 3.5f * hash(seed + i + 40) * t;
            const Vec3 p{foot.x + spread * std::cos(a), (5 + 5 * hash(seed + i + 80)) * t - 11 * t * t, foot.z + spread * std::sin(a)};
            const float size = 0.28f * (1.2f - t);
            ras.quad({p + Vec3{-size, 0, 0}}, {p + Vec3{0, size, 0}}, {p + Vec3{size, 0, 0}}, {p + Vec3{0, -size, 0}}, Material::White);
        }
    }
}

}  // namespace

// Dolphins swim along with the boat and leap in small groups ahead of it.
void drawDolphins(const Rasterizer& ras, const Boat& boat) {
    constexpr float kPeriod = 9.5f, kDuration = 1.9f;
    const float t = ras.time + 5.5f;
    const int leap = static_cast<int>(t / kPeriod);
    if (leap == 0) return;
    const int seed = leap * 211;
    const float heading = hash(seed + 1) < 0.5f ? -1.f : 1.f;
    const int count = 1 + static_cast<int>(3 * hash(seed + 2));
    for (int i = 0; i < count; i++) {
        const float progress = (t - leap * kPeriod - i * 0.45f) / kDuration;
        const Vec3 center{boat.x + 14 * (hash(seed + 3) - 0.5f) - heading * i * 3.f, 0, boat.z + 28 + 6 * hash(seed + 4) + i * 5.f};
        drawDolphin(ras, progress, center, heading, seed + 20 * i);
    }
}
