// Triangles with a depth buffer, lit and dithered with the few colors of the palette.
#pragma once
#include "maths.hpp"

// Solid objects, two screen pixels wide per cell, with a depth buffer.
struct Layer {
    static constexpr uint8_t kEmpty = 0xFF;
    std::array<uint8_t, (W / 2) * H> color;
    std::array<float, (W / 2) * H> nearness;  // 1 / distance
    void clear() { color.fill(kEmpty); nearness.fill(0); }
};

enum class Material {
    Black, White, Lamp, Cyan, Red, Orange, Neon,  // plain colors
    Trunk, Leaf, Sand, Dolphin, Tower, Stone, Wood, Sail, Hull, Glass,
    Foam,  // lies flat on the water; light = how dense it is
    Beam,  // see-through; light = how bright it is
};

struct Vertex {
    Vec3 p;
    float light = 0, u = 0, v = 0;
};

const Vec3 kSunDirection = normalize({0, 0.25f, 1});


// Light wraps a little around objects, otherwise everything seen against the sun would stay flat.
inline float lightOn(Vec3 normal) { return std::clamp((dot(normal, kSunDirection) + 0.35f) / 1.35f, 0.f, 1.f); }

constexpr int kSeeThrough = -1;

// Color of a point. Far objects are pure silhouettes, as in the original picture; light and
// detail appear as they come closer. Shades are dithered by alternating rows, like the sky.
int shade(Material, float light, float u, float v, float distance, int row, float time);

struct Rasterizer {
    Layer& layer;
    const Camera& cam;
    float time;
    float night = 0;
    bool mirrored = false;  // draw the reflection in the water instead of the object
    float cosYaw = std::cos(cam.yaw), sinYaw = std::sin(cam.yaw);
    float horizon = kHorizon + cam.pitch;

    static constexpr float kNear = 1.f;

    Vec3 toView(Vec3 p) const {
        // Far objects sink below the horizon, like ships at sea: new islands rise out of the water.
        const float dx = p.x - cam.x, dz = p.z - cam.z;
        const float over = std::max(0.f, std::sqrt(dx * dx + dz * dz) - 330.f);
        const float y = p.y - over * over * 0.00046f;
        return {dx * cosYaw - dz * sinYaw, (mirrored ? -y : y) - cam.y, dx * sinYaw + dz * cosYaw};
    }

    // Light on a thin surface seen from either side; some of it shines through.
    float thinLight(Vec3 p, Vec3 normal) const {
        if (dot(normal, Vec3{cam.x, cam.y, cam.z} - p) < 0) normal = normal * -1.f;
        return std::max(lightOn(normal), 0.45f * std::fabs(dot(normal, kSunDirection)));
    }

    // Light on the visible side of a flat, opaque face.
    float faceLight(Vec3 p, Vec3 normal) const {
        return lightOn(dot(normal, Vec3{cam.x, cam.y, cam.z} - p) < 0 ? normal * -1.f : normal);
    }

    void triangle(const Vertex& a, const Vertex& b, const Vertex& c, Material material) const {
        Vertex in[3] = {a, b, c}, out[4];
        for (Vertex& v : in) v.p = toView(v.p);
        int n = 0;
        for (int i = 0; i < 3; i++) {
            const Vertex &p = in[i], &q = in[(i + 1) % 3];
            if (p.p.z >= kNear) out[n++] = p;
            if ((p.p.z >= kNear) != (q.p.z >= kNear)) {
                const float t = (kNear - p.p.z) / (q.p.z - p.p.z);
                out[n++] = {lerp(p.p, q.p, t), std::lerp(p.light, q.light, t), std::lerp(p.u, q.u, t), std::lerp(p.v, q.v, t)};
            }
        }
        for (int i = 2; i < n; i++) fill(out[0], out[i - 1], out[i], material);
    }

    void quad(const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d, Material material) const {
        triangle(a, b, c, material);
        triangle(a, c, d, material);
    }

private:
    void fill(const Vertex& va, const Vertex& vb, const Vertex& vc, Material material) const {
        struct P { float x, y, w; };
        const auto project = [&](Vec3 v) {
            return P{(W / 2 + kFocal * v.x / v.z) * 0.5f, horizon - kFocal * v.y / v.z, 1.f / v.z};
        };
        const P p = project(va.p), q = project(vb.p), r = project(vc.p);
        const float area = (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
        if (std::fabs(area) < 1e-6f) return;
        const int x0 = static_cast<int>(std::max(0.f, std::floor(std::min({p.x, q.x, r.x}))));
        const int x1 = static_cast<int>(std::min(W / 2 - 1.f, std::ceil(std::max({p.x, q.x, r.x}))));
        const int y0 = static_cast<int>(std::max(0.f, std::floor(std::min({p.y, q.y, r.y}))));
        const int y1 = static_cast<int>(std::min(H - 1.f, std::ceil(std::max({p.y, q.y, r.y}))));
        const float inv = 1.f / area;
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                const float sx = x + 0.5f, sy = y + 0.5f;
                float a = ((q.x - sx) * (r.y - sy) - (q.y - sy) * (r.x - sx)) * inv;
                float b = ((r.x - sx) * (p.y - sy) - (r.y - sy) * (p.x - sx)) * inv;
                float c = 1.f - a - b;
                if (a < 0 || b < 0 || c < 0) continue;
                const float w = a * p.w + b * q.w + c * r.w;
                const size_t i = static_cast<size_t>(y) * (W / 2) + x;
                if (w <= layer.nearness[i]) continue;
                // Skip what is on the wrong side of the water, and leave the bright horizon line visible.
                const float waterline = kFocal * cam.y * w;
                if (material != Material::Foam && (mirrored ? sy - horizon < waterline : sy - horizon > waterline - 1.4f)) continue;
                a *= p.w / w, b *= q.w / w, c *= r.w / w;  // perspective correction
                const int color = shade(material, a * va.light + b * vb.light + c * vc.light,
                                        a * va.u + b * vb.u + c * vc.u, a * va.v + b * vb.v + c * vc.v, 1.f / w, y, time);
                if (color == kSeeThrough) continue;
                layer.color[i] = static_cast<uint8_t>(color);
                if (material != Material::Beam) layer.nearness[i] = w;
            }
        }
    }
};

// Simple solids placed in the world: a position and three axes.
struct Model {
    const Rasterizer& ras;
    Vec3 origin, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};

    static Model placed(const Rasterizer&, Vec3 origin, float yaw, float scale = 1);

    Vec3 at(Vec3 p) const { return origin + x * p.x + y * p.y + z * p.z; }
    Vec3 dir(Vec3 n) const { return normalize(x * n.x + y * n.y + z * n.z); }

    void face(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Material) const;
    void face(Vec3 a, Vec3 b, Vec3 c, Material material) const { face(a, b, c, c, material); }
    void box(Vec3 center, Vec3 half, Material) const;
    // Upright tube or cone; u runs from 0 at the bottom to 1 at the top.
    void tube(Vec3 bottom, float height, float bottomRadius, float topRadius, int sides, Material, float turn = 0) const;
};
