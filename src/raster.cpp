#include "raster.hpp"

// Color of a point. Far objects are pure silhouettes, as in the original picture; light and
// detail appear as they come closer. Shades are dithered by alternating rows, like the sky.
int shade(Material material, float light, float u, float v, float distance, int row, float time) {
    static constexpr Color kWarm[4] = {Black, DarkRed, Pink, Yellow};
    static constexpr Color kBark[4] = {Black, DarkRed, DarkRed, Pink};
    static constexpr Color kSea[4] = {Black, Blue, LightBlue, White};
    static constexpr Color kStone[4] = {Black, Grey, LightBlue, White};
    static constexpr Color kPaint[4] = {Blue, LightBlue, White, White};
    static constexpr Color kBand[4] = {Black, DarkRed, Red, Red};
    static constexpr Color kCloth[4] = {DarkRed, Pink, White, White};
    const float close = std::clamp((230.f - distance) / 110.f, 0.f, 1.f);
    const auto pick = [&](const Color (&ramp)[4], float level) {
        return ramp[std::clamp(static_cast<int>(level * close * 3 + (row & 1 ? 0.8f : 0.2f)), 0, 3)];
    };
    switch (material) {
        case Material::Black: return Black;
        case Material::White: return White;
        case Material::Trunk: return pick(kBark, fract(u * 13) < 0.3f ? light * 0.4f : light * 1.1f);
        case Material::Leaf: {
            // u runs along the frond, v from the midrib to the edge: cut the edge into leaflets.
            const float notch = std::fabs(fract(u * 10) * 2 - 1);
            if (v > 1 - 0.85f * close * notch) return kSeeThrough;
            return pick(kWarm, light);
        }
        case Material::Sand: {
            // v is the height above the water: foam on the shore, sand, then dark undergrowth.
            const float foam = 0.35f + 0.25f * std::sin(time * 1.6f + u * 9) + 0.15f * std::sin(u * 31);
            if (close > 0.15f && v < foam) return row & 1 ? White : LightBlue;
            return pick(kWarm, v > 5.5f ? light * 0.45f : light * 1.2f);
        }
        case Material::Dolphin: return pick(kSea, light);
        case Material::Lamp: return Lamp;
        case Material::Cyan: return Cyan;
        case Material::Red: return Red;
        case Material::Orange: return Orange;
        case Material::Neon: return GridPink;
        case Material::Tower: return fract(u * 2.5f) < 0.5f ? pick(kBand, light + 0.15f) : pick(kSea, light + 0.2f);
        case Material::Stone: return pick(kStone, 0.32f + 0.7f * light);  // pale enough to read in the shade
        case Material::Wood: return pick(kBark, light * 1.3f);
        case Material::Sail: return close > 0 ? pick(kCloth, light) : Black;
        case Material::Hull: return pick(kPaint, light);
        case Material::Glass: return row & 1 ? kSeeThrough : Cyan;
        case Material::Foam: {
            // u and v are the position on the water, so the specks stay in place.
            const float speck = hash(static_cast<int>(std::floor(u * 2.6f)) * 7919 + static_cast<int>(std::floor(v * 1.3f)) * 104729);
            if (speck > light) return kSeeThrough;
            return speck < light * 0.6f ? White : LightBlue;
        }
        case Material::Beam: return row % (light > 0.55f ? 2 : light > 0.25f ? 4 : 8) == 0 && light > 0.05f ? White : kSeeThrough;
    }
    return Black;
}

Model Model::placed(const Rasterizer& ras, Vec3 origin, float yaw, float scale) {
    const float c = std::cos(yaw) * scale, s = std::sin(yaw) * scale;
    return {ras, origin, {c, 0, -s}, {0, scale, 0}, {s, 0, c}};
}

void Model::face(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Material material) const {
    a = at(a), b = at(b), c = at(c), d = at(d);
    const float light = ras.faceLight(a, normalize(cross(b - a, c - a)));
    ras.quad({a, light, 0, 0}, {b, light, 1, 0}, {c, light, 1, 1}, {d, light, 0, 1}, material);
}

void Model::box(Vec3 o, Vec3 h, Material material) const {
    const auto corner = [&](int i) {
        return o + Vec3{i & 1 ? h.x : -h.x, i & 2 ? h.y : -h.y, i & 4 ? h.z : -h.z};
    };
    static constexpr int kFaces[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
    for (const auto& f : kFaces) face(corner(f[0]), corner(f[1]), corner(f[2]), corner(f[3]), material);
}

void Model::tube(Vec3 bottom, float height, float r0, float r1, int sides, Material material, float turn) const {
    const auto rim = [&](int i, float t) {
        const float a = turn + 2 * kPi * i / sides, r = std::lerp(r0, r1, t);
        const Vec3 normal{std::cos(a) * height, r0 - r1, std::sin(a) * height};
        return Vertex{at(bottom + Vec3{r * std::cos(a), height * t, r * std::sin(a)}), lightOn(dir(normal)), t, 0};
    };
    for (int i = 0; i < sides; i++) ras.quad(rim(i, 0), rim(i, 1), rim(i + 1, 1), rim(i + 1, 0), material);
}
