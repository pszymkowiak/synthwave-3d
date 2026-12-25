#include <array>

#include "parts.hpp"

namespace {

// ---- Palm trees ------------------------------------------------------------------------------

struct Placement { Vec3 origin; float yaw = 0, scale = 1; };

struct Frond { float azimuth, elevation, length, droop, width; };
struct Palm {
    Vec3 base, bend, crown;  // trunk: quadratic curve
    float baseRadius, topRadius;
    std::vector<Frond> fronds;
};

const std::vector<Palm>& palmModels() {
    static const std::vector<Palm> models = {
#include "palms.inc"
    };
    return models;
}

void drawPalm(const Rasterizer& ras, const Palm& palm, const Placement& place) {
    const float c = std::cos(place.yaw), s = std::sin(place.yaw);
    const auto turn = [&](Vec3 p) { return Vec3{p.x * c + p.z * s, p.y, p.z * c - p.x * s}; };
    const auto world = [&](Vec3 p) { return place.origin + turn(p * place.scale); };
    const float phase = palm.base.x + place.origin.z;
    // Wind is an offset that is zero at time 0, so the first frame is the original picture.
    const auto wind = [&](float speed, float offset) { return std::sin(ras.time * speed + offset) - std::sin(offset); };
    const Vec3 crown = palm.crown + Vec3{0.7f * wind(0.7f, phase), 0, 0.5f * wind(0.6f, phase + 1)};

    // Trunk: a tapered tube along a quadratic curve.
    constexpr int kSegments = 10, kSides = 8;
    const auto ring = [&](int i, int side) {
        const float t = static_cast<float>(i) / kSegments;
        const Vec3 p = lerp(lerp(palm.base, palm.bend, t), lerp(palm.bend, crown, t), t);
        const Vec3 along = normalize(lerp(palm.bend - palm.base, crown - palm.bend, t));
        const Vec3 u = normalize(cross(along, {0, 0, 1})), v = cross(along, u);
        const float a = 2 * kPi * side / kSides, r = std::lerp(palm.baseRadius, palm.topRadius, t);
        const Vec3 normal = u * std::cos(a) + v * std::sin(a);
        return Vertex{world(p + normal * r), lightOn(turn(normal)), t, 0};
    };
    for (int i = 0; i < kSegments; i++)
        for (int k = 0; k < kSides; k++)
            ras.quad(ring(i, k), ring(i + 1, k), ring(i + 1, k + 1), ring(i, k + 1), Material::Trunk);

    // Fronds: arched strips folded along the midrib, so they have thickness from every side.
    constexpr int kSteps = 9;
    for (size_t n = 0; n < palm.fronds.size(); n++) {
        const Frond& fr = palm.fronds[n];
        const float az = fr.azimuth + 0.03f * wind(0.9f, phase + n);
        const float el = fr.elevation + 0.045f * wind(1.4f, phase + n * 1.7f);
        const Vec3 out{std::cos(az), 0, std::sin(az)}, side{-out.z, 0, out.x};
        const auto rib = [&](float t) {
            return crown + out * (fr.length * std::cos(el) * t) +
                   Vec3{0, fr.length * (std::sin(el) * t - fr.droop * t * t), 0};
        };
        struct Section { Vec3 left, mid, right; };
        const auto section = [&](float t) {
            const float w = fr.width * std::pow(t < 0.35f ? 0.4f + 0.6f * t / 0.35f : (1 - t) / 0.65f, 0.55f);
            const Vec3 p = rib(t), fold{0, -0.7f * w, 0};
            return Section{world(p + side * (0.6f * w) + fold), world(p), world(p - side * (0.6f * w) + fold)};
        };
        Section prev = section(0);
        for (int i = 1; i <= kSteps; i++) {
            const float t0 = static_cast<float>(i - 1) / kSteps, t1 = static_cast<float>(i) / kSteps;
            const Section now = section(t1);
            const auto half = [&](Vec3 edge0, Vec3 edge1) {
                const Vec3 normal = normalize(cross(now.mid - prev.mid, edge0 - prev.mid));
                const float light = ras.thinLight(prev.mid, normal);
                ras.quad({edge0, light, t0, 1}, {edge1, light, t1, 1}, {now.mid, light, t1, 0}, {prev.mid, light, t0, 0}, Material::Leaf);
            };
            half(prev.left, now.left);
            half(prev.right, now.right);
            prev = now;
        }
    }
}

// ---- Islands ---------------------------------------------------------------------------------

constexpr float kPairSpacing = 700.f;

float islandHeight(const Island& isle, float rho) { return isle.height * (1.f - std::pow(rho, 2.5f)); }

void drawIsland(const Rasterizer& ras, const Island& isle) {
    constexpr int kSides = 36, kRings = 8;
    const auto at = [&](int ring, int side) {
        const float rho = static_cast<float>(ring) / kRings, a = 2 * kPi * side / kSides;
        const float slope = 2.5f * isle.height * std::pow(rho, 1.5f), h = islandHeight(isle, rho);
        const Vec3 normal = normalize({slope * std::cos(a) / isle.radiusX, 1, slope * std::sin(a) / isle.radiusZ});
        return Vertex{{isle.x + isle.radiusX * rho * std::cos(a), h, isle.z + isle.radiusZ * rho * std::sin(a)}, lightOn(normal), a, h};
    };
    for (int r = 0; r < kRings; r++)
        for (int s = 0; s < kSides; s++)
            ras.quad(at(r, s), at(r + 1, s), at(r + 1, s + 1), at(r, s + 1), Material::Sand);

    // Tufts of grass around the top.
    for (int i = 0; i < 14; i++) {
        const int seed = i * 7 + static_cast<int>(isle.z + isle.x);
        const float a = 2 * kPi * hash(seed), rho = 0.45f * std::sqrt(hash(seed + 1));
        const Vec3 p{isle.x + isle.radiusX * rho * std::cos(a), islandHeight(isle, rho) - 0.5f,
                     isle.z + isle.radiusZ * rho * std::sin(a)};
        const float size = 1.5f + 2.f * hash(seed + 2);
        for (const Vec3 across : {Vec3{size, 0, 0}, Vec3{0, 0, size}})
            ras.triangle({p - across}, {p + across}, {p + Vec3{0, 1.6f, 0}}, Material::Black);
    }
}

// ---- Landmarks -------------------------------------------------------------------------------

enum class Landmark { None, Moai, Lighthouse, Hut, Sailboat };

// The cruise passes close to one island of each pair, left and right in turn; that one gets the
// landmarks in order, the other one gets another of them.
Landmark landmarkOf(int pair, int side) {
    constexpr Landmark kOrder[] = {Landmark::Moai, Landmark::Lighthouse, Landmark::Hut, Landmark::Sailboat};
    if (pair == 0) return Landmark::None;
    return kOrder[static_cast<size_t>(pair - 1 + (side == pair % 2 ? 0 : 2)) % std::size(kOrder)];
}

constexpr float kLanternHeight = 51;

// Height of the ground of an island at a point.
float groundAt(const Island& isle, float x, float z) {
    const float dx = (x - isle.x) / isle.radiusX, dz = (z - isle.z) / isle.radiusZ;
    return islandHeight(isle, std::min(1.f, std::sqrt(dx * dx + dz * dz)));
}

void drawLighthouse(const Model& m) {
    m.tube({0, -3, 0}, 49, 6.5f, 4, 12, Material::Tower);
    m.tube({0, 46, 0}, 1.6f, 5.6f, 5.6f, 12, Material::Stone);
    m.tube({0, 47.5f, 0}, 7, 2.8f, 2.8f, 8, Material::Lamp);
    m.tube({0, 54.5f, 0}, 5, 4.2f, 0.2f, 12, Material::Tower);
    m.box({0, 5, 6}, {1.4f, 3, 0.6f}, Material::Black);
    for (const float y : {18.f, 32.f}) m.box({0, y, 5.2f}, {0.7f, 1.2f, 0.4f}, Material::Lamp);
}

void drawHut(const Model& m, const Island& isle) {
    for (const float x : {-7.f, 7.f})
        for (const float z : {-5.5f, 5.5f}) m.box({x, 1, z}, {0.7f, 6, 0.7f}, Material::Wood);
    m.box({0, 7, 2}, {10, 0.6f, 9}, Material::Wood);
    m.box({0, 12.5f, 0}, {7.5f, 5, 6}, Material::Wood);
    m.tube({0, 16.5f, 0}, 10, 13.5f, 0.3f, 4, Material::Trunk, kPi / 4);
    // The windows go right through the walls, so both sides are lit.
    for (const float x : {-4.4f, 4.4f}) m.box({x, 12.8f, 0}, {1.4f, 1.5f, 6.2f}, Material::Lamp);
    m.box({0, 12.8f, 0}, {7.7f, 1.5f, 1.6f}, Material::Lamp);
    m.box({0, 10.8f, 3}, {1.6f, 3.4f, 3.3f}, Material::Black);

    // Camp fire on the beach.
    Vec3 fire = m.at({17, 0, 13});
    fire.y = groundAt(isle, fire.x, fire.z);
    const Model camp = Model::placed(m.ras, fire, 0);
    camp.box({0, 0.3f, 0}, {2.4f, 0.4f, 0.5f}, Material::Black);
    for (int i = 0; i < 4; i++) {
        const float a = kPi * i / 4, flicker = std::sin(m.ras.time * (9 + 2.3f * i) + i * 2);
        const Vec3 across{1.7f * std::cos(a), 0, 1.7f * std::sin(a)}, lean{0.5f * flicker, 5.5f + 1.6f * flicker, 0};
        camp.face(across * -1.f, across, lean, Material::Orange);
        camp.face(across * -0.5f, across * 0.5f, lean * 0.6f, Material::Lamp);
    }
}

void drawMoai(const Model& row) {
    for (int i = -1; i <= 1; i++) {
        const Model m{row.ras, row.at({i * 15.f, i ? 0.f : 1.f, 0}), row.x, row.y, row.z};
        m.box({0, 4, 0}, {5.4f, 7, 3.6f}, Material::Stone);
        m.box({0, 20, 0.4f}, {4, 9.5f, 3.4f}, Material::Stone);
        m.box({0, 24.5f, 3.9f}, {4.3f, 1.2f, 1.2f}, Material::Stone);
        m.box({0, 20.5f, 4.6f}, {1.1f, 3.6f, 1.3f}, Material::Stone);
        m.box({0, 22.2f, 3.5f}, {3.5f, 1.2f, 0.4f}, Material::Black);  // deep eyes under the brow
        m.box({0, 14.6f, 3.6f}, {2.4f, 0.5f, 0.4f}, Material::Black);  // mouth
        for (const float s : {-1.f, 1.f}) {
            m.box({s * 4.4f, 20, 0}, {0.6f, 4.6f, 1.3f}, Material::Stone);
        }
        if (i == 0) m.tube({0, 29.5f, 0}, 4.5f, 4.4f, 4, 10, Material::Trunk);
    }
}

void drawSailboat(const Model& m) {
    struct Rib { float z, deck, top, keel; };
    constexpr Rib kRibs[] = {{-13, 3, 3.4f, 0.4f}, {-6, 4, 3, -1}, {3, 3.8f, 3.1f, -1.2f}, {10, 1.8f, 3.9f, -0.4f}, {15, 0.1f, 4.8f, 3}};
    for (size_t i = 0; i + 1 < std::size(kRibs); i++) {
        const Rib &a = kRibs[i], &b = kRibs[i + 1];
        for (const float s : {-1.f, 1.f})
            m.face({s * a.deck, a.top, a.z}, {s * b.deck, b.top, b.z}, {0, b.keel, b.z}, {0, a.keel, a.z}, Material::Hull);
        m.face({-a.deck, a.top, a.z}, {a.deck, a.top, a.z}, {b.deck, b.top, b.z}, {-b.deck, b.top, b.z}, Material::Wood);
    }
    m.box({0, 4.5f, -4}, {2.2f, 1.6f, 4}, Material::Wood);
    m.box({0, 4.8f, -4}, {2.4f, 0.6f, 2.6f}, Material::Lamp);
    m.tube({0, 3, 2}, 45, 0.55f, 0.35f, 5, Material::Wood);
    m.tube({0, 47.5f, 2}, 1.4f, 0.8f, 0.8f, 5, Material::Lamp);
    const float belly = 2.5f + 0.7f * std::sin(m.ras.time * 0.8f);
    m.face({0, 46, 1.6f}, {belly, 24, -2.5f}, {0, 8, 1.6f}, Material::Sail);
    m.face({0, 46, 1.6f}, {0, 8.5f, -13}, {belly, 24, -2.5f}, Material::Sail);
    m.face({0, 8, 1.6f}, {belly, 24, -2.5f}, {0, 8.5f, -13}, Material::Sail);
    m.face({0, 41, 2.6f}, {belly * 0.7f, 18, 6}, {0, 8, 3}, Material::Sail);
    m.face({0, 41, 2.6f}, {0, 5.5f, 14}, {belly * 0.7f, 18, 6}, Material::Sail);
    m.face({0, 8, 3}, {belly * 0.7f, 18, 6}, {0, 5.5f, 14}, Material::Sail);
}

void drawLandmark(const Rasterizer& ras, int pair, int side) {
    const Island isle = islandAt(pair, side);
    // Models look along +z: turn them towards the channel, and a little towards the incoming boat.
    const float inward = side ? -1.f : 1.f;
    const float yaw = inward * (kPi / 2 + 0.35f);
    const Vec3 top{isle.x, isle.height - 0.8f, isle.z};
    switch (landmarkOf(pair, side)) {
        case Landmark::None: break;
        case Landmark::Moai: drawMoai(Model::placed(ras, top + Vec3{inward * isle.radiusX * 0.2f, -0.6f, 0}, yaw)); break;
        case Landmark::Lighthouse: drawLighthouse(Model::placed(ras, top, yaw)); break;
        case Landmark::Hut: drawHut(Model::placed(ras, top, yaw), isle); break;
        case Landmark::Sailboat: {
            const float swell = std::sin(ras.time * 0.9f);
            Model m = Model::placed(ras, {isle.x + inward * (isle.radiusX + 10), 0.2f + 0.3f * swell, isle.z - 12}, inward * 0.5f);
            const float roll = 0.05f * std::sin(ras.time * 0.7f);
            const Vec3 x = m.x;
            m.x = x * std::cos(roll) + m.y * std::sin(roll);
            m.y = m.y * std::cos(roll) - x * std::sin(roll);
            drawSailboat(m);
            break;
        }
    }
}

void drawPair(const Rasterizer& ras, int pair) {
    const auto& models = palmModels();
    for (int side = 0; side < 2; side++) {
        const Island isle = islandAt(pair, side);
        drawIsland(ras, isle);
        if (pair == 0) continue;
        const int seed = pair * 97 + side * 31;
        const Landmark landmark = landmarkOf(pair, side);
        drawLandmark(ras, pair, side);
        const bool onTop = landmark != Landmark::Sailboat;  // leave room for what stands in the middle
        const int palms = 1 + static_cast<int>(3 * hash(seed + 5));
        for (int i = 0; i < palms; i++) {
            const int s = seed + 10 + i * 5;
            const Palm& model = models[static_cast<size_t>(hash(s) * models.size())];
            // Spread the palms around the island so that their trunks do not overlap.
            const float a = 2 * kPi * (hash(seed + 6) + (i + 0.4f * hash(s + 1)) / palms), rho = (onTop ? 0.48f : 0.25f) + 0.2f * hash(s + 2);
            Placement place;
            place.yaw = 2 * kPi * hash(s + 3);
            place.scale = 0.75f + 0.5f * hash(s + 4);
            // Models are stored around their picture position: bring the foot of the trunk to the island.
            const float c = std::cos(place.yaw), n = std::sin(place.yaw);
            const Vec3 foot = model.base * place.scale;
            place.origin = {isle.x + isle.radiusX * rho * std::cos(a) - (foot.x * c + foot.z * n),
                            islandHeight(isle, rho) - 1.f - foot.y,
                            isle.z + isle.radiusZ * rho * std::sin(a) - (foot.z * c - foot.x * n)};
            drawPalm(ras, model, place);
        }
    }
    if (pair == 0)  // the composition of the original picture
        for (const Palm& model : models) drawPalm(ras, model, {{0, 0, pairZ(0)}});
}

}  // namespace

float pairZ(int pair) { return kIslandZ + kPairSpacing * pair; }

int firstPairAfter(float z) { return std::max(0, static_cast<int>(std::ceil((z - kIslandZ) / kPairSpacing))); }

Island islandAt(int pair, int side) {
    if (pair == 0) return side ? Island{218, pairZ(0), 72, 50, 9} : Island{-182, pairZ(0), 84, 50, 9};
    const int seed = pair * 97 + side * 31;
    return {(side ? 1.f : -1.f) * (165 + 60 * hash(seed)), pairZ(pair) + 260 * (hash(seed + 1) - 0.5f),
            60 + 35 * hash(seed + 2), 45 + 30 * hash(seed + 3), 7 + 5 * hash(seed + 4)};
}

void drawIslands(const Rasterizer& ras) {
    const int next = firstPairAfter(ras.cam.z);
    for (int pair = std::max(0, next - 2); pair <= next + 1; pair++) {
        // Beyond this distance shade() leaves only silhouettes, which cast no visible reflection.
        if (ras.mirrored && std::fabs(pairZ(pair) - ras.cam.z) > 420) continue;
        drawPair(ras, pair);
    }
}

void drawLighthouseBeams(const Rasterizer& ras) {
    if (ras.night <= 0.05f) return;
    const int next = firstPairAfter(ras.cam.z);
    for (int pair = std::max(0, next - 2); pair <= next + 1; pair++) {
        for (int side = 0; side < 2; side++) {
            if (landmarkOf(pair, side) != Landmark::Lighthouse) continue;
            const Island isle = islandAt(pair, side);
            const Vec3 lantern{isle.x, isle.height - 0.8f + kLanternHeight, isle.z};
            const Vec3 toCamera = normalize(Vec3{ras.cam.x, lantern.y, ras.cam.z} - lantern);
            for (const float half : {0.f, kPi}) {
                const float a = ras.time * 0.8f + half;
                const Vec3 along{std::sin(a), -0.04f, std::cos(a)}, across{along.z, 0, -along.x};
                const Vec3 end = lantern + along * 230;
                for (const Vec3 spread : {across * 17.f, Vec3{0, 17, 0}}) {
                    const Vertex near0{lantern + spread * 0.08f, 0.9f * ras.night}, near1{lantern - spread * 0.08f, 0.9f * ras.night};
                    ras.quad(near0, {end + spread, 0}, {end - spread, 0}, near1, Material::Beam);
                }
                // Dazzling for a moment when it sweeps over the camera.
                const float glare = smoothstep(0.965f, 1, dot(toCamera, along)) * ras.night;
                if (glare > 0.05f) {
                    const Vec3 right{ras.cosYaw, 0, -ras.sinYaw}, up{0, 1, 0};
                    const Vec3 p = lantern + toCamera * 6;
                    for (const auto& [x, y] : {std::pair{30.f, 1.6f}, {1.6f, 22.f}, {7.f, 7.f}})
                        ras.quad({p + right * (x * glare)}, {p + up * (y * glare)}, {p - right * (x * glare)}, {p - up * (y * glare)}, Material::White);
                }
            }
        }
    }
}
