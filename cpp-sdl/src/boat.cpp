#include <array>

#include "parts.hpp"

namespace {

// Cross-sections of the hull from stern to bow: half-widths and heights of the deck edge and of the chine.
struct Rib { float z, deck, deckY, chine, chineY, keelY; };
constexpr std::array<Rib, 5> kRibs = {{{-3.0f, 1.05f, 0.78f, 0.9f, 0.1f, -0.2f},
                                       {-1.0f, 1.18f, 0.82f, 1.0f, 0.1f, -0.3f},
                                       {1.0f, 1.05f, 0.92f, 0.8f, 0.15f, -0.25f},
                                       {2.6f, 0.62f, 1.04f, 0.4f, 0.35f, 0.05f},
                                       {3.9f, 0.05f, 1.16f, 0.03f, 0.9f, 0.6f}}};

void drawHull(const Model& m) {
    const auto stripeY = [](const Rib& r, float t) { return std::lerp(r.chineY, r.deckY, t); };
    const auto stripeX = [](const Rib& r, float t) { return std::lerp(r.chine, r.deck, t); };
    for (size_t i = 0; i + 1 < kRibs.size(); i++) {
        const Rib &a = kRibs[i], &b = kRibs[i + 1];
        for (const float s : {-1.f, 1.f}) {
            const auto band = [&](float low, float high, Material material) {
                m.face({s * stripeX(a, low), stripeY(a, low), a.z}, {s * stripeX(b, low), stripeY(b, low), b.z},
                       {s * stripeX(b, high), stripeY(b, high), b.z}, {s * stripeX(a, high), stripeY(a, high), a.z}, material);
            };
            band(0, 0.45f, Material::Hull);
            band(0.45f, 0.72f, Material::Neon);
            band(0.72f, 1, Material::Hull);
            m.face({s * a.chine, a.chineY, a.z}, {s * b.chine, b.chineY, b.z}, {0, b.keelY, b.z}, {0, a.keelY, a.z}, Material::Hull);
        }
        m.face({-a.deck, a.deckY, a.z}, {a.deck, a.deckY, a.z}, {b.deck, b.deckY, b.z}, {-b.deck, b.deckY, b.z}, Material::Hull);
    }
    const Rib& stern = kRibs[0];
    m.face({-stern.deck, stern.deckY, stern.z}, {stern.deck, stern.deckY, stern.z}, {stern.chine, stern.chineY, stern.z}, {-stern.chine, stern.chineY, stern.z}, Material::Hull);
    m.face({-stern.chine, stern.chineY, stern.z}, {stern.chine, stern.chineY, stern.z}, {0, stern.keelY, stern.z}, Material::Hull);
}

}  // namespace

void drawBoat(const Rasterizer& ras, const Boat& boat) {
    if (!boat.present) return;
    Model m = Model::placed(ras, {boat.x, boat.lift, boat.z}, boat.heading);
    // Nose up, then lean into the turn.
    const Vec3 z = m.z * std::cos(boat.pitch) + m.y * std::sin(boat.pitch), up = m.y * std::cos(boat.pitch) - m.z * std::sin(boat.pitch);
    const Vec3 x = m.x;
    m.z = z;
    m.x = x * std::cos(boat.roll) + up * std::sin(boat.roll);
    m.y = up * std::cos(boat.roll) - x * std::sin(boat.roll);

    drawHull(m);
    m.box({0, 0.86f, -1.2f}, {0.82f, 0.06f, 1.15f}, Material::Black);  // cockpit
    m.box({0, 1.0f, -2.2f}, {0.8f, 0.24f, 0.16f}, Material::Neon);     // bench
    m.face({-0.92f, 0.95f, 0.55f}, {0.92f, 0.95f, 0.55f}, {0.72f, 1.5f, 0}, {-0.72f, 1.5f, 0}, Material::Glass);
    // The driver, scarf in the wind.
    m.box({-0.35f, 1.2f, -1.1f}, {0.26f, 0.34f, 0.16f}, Material::Neon);
    m.box({-0.35f, 1.74f, -1.08f}, {0.16f, 0.19f, 0.17f}, Material::Black);
    const float flap = 0.12f * std::sin(ras.time * 11);
    m.face({-0.35f, 1.56f, -1.2f}, {-0.35f, 1.42f, -1.2f}, {-0.3f + flap, 1.52f + flap, -2.1f}, Material::Red);
    // Engine and lights.
    m.box({0, 0.62f, -3.2f}, {0.24f, 0.36f, 0.22f}, Material::Dolphin);
    m.box({0, 1.02f, -3.2f}, {0.3f, 0.07f, 0.28f}, Material::Neon);
    for (const float s : {-1.f, 1.f}) m.box({s * 0.78f, 0.62f, -3.03f}, {0.17f, 0.08f, 0.05f}, Material::Red);

    // Spray thrown aside by the hull, and the plume of the engine.
    const float power = smoothstep(6, 30, boat.speed);
    if (power <= 0 || ras.mirrored) return;
    for (int i = 0; i < 34; i++) {
        const float t = fract(ras.time * 2.1f + hash(i)), side = i & 1 ? 1.f : -1.f;
        const bool plume = i >= 24;
        const float wild = hash(i + 60);
        const Vec3 p = plume ? Vec3{side * wild * 0.7f * t, (2.4f + 1.5f * wild) * t - 3.6f * t * t, -3.4f - 3.5f * t}
                             : Vec3{side * (0.75f + (1 + 1.4f * wild) * t), (1.3f + wild) * t - 2.3f * t * t, 1.6f - 4.5f * t - wild};
        const float size = 0.13f * power * (1.3f - t);
        m.face(p + Vec3{-size, 0, 0}, p + Vec3{0, size, 0}, p + Vec3{size, 0, 0}, p + Vec3{0, -size, 0}, i % 3 ? Material::White : Material::Dolphin);
    }
}

void drawWake(const Rasterizer& ras, const Boat& boat, std::span<const WakePoint> wake) {
    constexpr float kReach = 70, kLevel = 0.03f;
    if (!boat.present) return;
    WakePoint a{boat.x - 3 * std::sin(boat.heading), boat.z - 3 * std::cos(boat.heading), wake.empty() ? 0 : wake.back().strength};
    float behind = 0;
    for (size_t i = wake.size(); i-- > 0;) {
        const WakePoint b = wake[i];
        const float dx = a.x - b.x, dz = a.z - b.z, length = std::sqrt(dx * dx + dz * dz);
        if (length < 0.05f || dx * std::sin(boat.heading) + dz * std::cos(boat.heading) < 0) continue;
        const Vec3 across{dz / length, 0, -dx / length};
        const float next = behind + length;
        const auto strip = [&](float offset0, float offset1, float half0, float half1, float density) {
            const auto corner = [&](const WakePoint& p, float offset, float distance) {
                const Vec3 q = Vec3{p.x, kLevel, p.z} + across * offset;
                return Vertex{q, density * p.strength * std::max(0.f, 1 - distance / kReach), q.x, q.z};
            };
            ras.quad(corner(a, offset0 - half0, behind), corner(a, offset0 + half0, behind),
                     corner(b, offset1 + half1, next), corner(b, offset1 - half1, next), Material::Foam);
        };
        strip(0, 0, 0.55f + 0.035f * behind, 0.55f + 0.035f * next, 0.75f);
        for (const float s : {-1.f, 1.f})
            strip(s * (0.8f + 0.24f * behind), s * (0.8f + 0.24f * next), 0.16f + 0.02f * behind, 0.16f + 0.02f * next, 1);
        behind = next;
        a = b;
        if (behind > kReach) break;
    }
}
