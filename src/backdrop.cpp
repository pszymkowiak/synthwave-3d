// Everything that is not made of triangles: sky, sun, moon, city, water.
#include <array>
#include <string_view>

#include "parts.hpp"

namespace {

// ---- Raster bars, one letter per screen row -------------------------------------------------

constexpr Color colorOf(char c) {
    switch (c) {
        case 'W': return White;
        case 'b': return Blue;
        case 'p': return Purple;
        case 'k': return Pink;
        case 'Y': return Yellow;
        case 'r': return DarkRed;
        default: return Black;
    }
}

// Sky, from row 35 down to the horizon line. Everything above is black.
constexpr int kSkyTop = 35;
constexpr std::string_view kSky =
    "b...b...b.b.b.b.bbb.bbb.bbbbbbbbbbbbbbbbbbbbbbbb"      // 35-82
    "pbbbpbbbpbpbpbpbpppbppppppppppppppppppppkpppkpkpkpkp"  // 83-134
    "kkkkkkkkkkkkYkYkYYYW";                                 // 135-154
static_assert(kSky.size() == 120);

// Sun, rows 72-153, before the see-through stripes are cut out.
constexpr int kSunTop = 72;
constexpr std::string_view kSun =
    "WWYWYWYYYYYYYYYYYYYYYYYYYYYYYY"  // 72-101
    "kYkYkYkYkkkYkkkkkkkkkkkk"        // 102-125
    "rkkkrrrrrrrrrrrrrrrrrrrrrrrr";   // 126-153
static_assert(kSun.size() == 82);

// Water, by row below the horizon. Everything closer is black.
constexpr std::string_view kWater =
    "Wkkkpkpkpppppppppppppp"  // 0-21
    "bpppbbppp"               // 22-30
    "b.bbbbbbb...b";          // 31-43

// Half-width of the sun's reflection on the far water, same indexing. 0 = no glint on that row.
constexpr std::array<int, 31> kGlint = {0, 0, 0, 38, 37, 0, 46, 0, 0, 54, 24, 24, 48, 0,  0, 34,
                                        34, 0, 0, 0, 0, 0, 0, 30, 0, 0, 0, 0, 22, 0, 22};

// Stripes cut in the sun: centre row and thickness as they slide down.
constexpr std::array<float, 7> kStripeRow = {87, 96, 107, 119, 133, 147, 161};
constexpr std::array<float, 7> kStripeSize = {0, 1, 1, 3, 3, 5, 6};

constexpr float kSunRadius = 72.3f, kSunRow = 144.f;

// ---- Water grid (world units) ----------------------------------------------------------------

constexpr float kCellX = 0.93f, kCellZ = 1.86f, kGridPhaseZ = 1.19f, kLineHalf = 0.05f;
constexpr float kRipple = 0.83f, kRipplePhase = 3.52f;

// ---- Sky ------------------------------------------------------------------------------------

struct Star { int16_t x, y; Color color; };
constexpr Star kStars[] = {
#include "stars.inc"
};

void drawStars(Frame& f, const Camera& cam, const Daylight& day, float time) {
    const int shift = static_cast<int>(std::lround(cam.pitch));
    const int last = std::min(H - 1, 154 + shift);
    for (int y = 0; y <= last; y++) {
        const int i = y - shift - kSkyTop;
        const Color c = i < 0 ? Black : colorOf(kSky[static_cast<size_t>(i)]);
        std::fill_n(&f.px[static_cast<size_t>(y) * W], W, c);
    }

    const auto plot = [&](float azimuth, int row, Color color, int id) {
        const float a = wrapAngle(azimuth - cam.yaw);
        const int y = row + shift;
        if (std::fabs(a) > 1.2f || y < 0 || y > last) return;
        const int x = static_cast<int>(std::floor((W / 2 + kFocal * std::tan(a)) / 2)) * 2;
        if (x < 0 || x + 1 >= W) return;
        // Twinkle: each star dims briefly, on its own period.
        const float beat = std::fmod(time * (0.25f + 0.3f * hash(id)) + 0.8f * hash(id + 500), 1.f);
        if (beat > 0.93f) color = color == White ? LightBlue : Grey;
        f.px[static_cast<size_t>(y) * W + x] = f.px[static_cast<size_t>(y) * W + x + 1] = color;
    };
    int id = 0;
    for (const Star& s : kStars) plot(std::atan((s.x + 1 - W / 2) / kFocal), s.y, s.color, id++);
    // The rest of the dome, outside the original picture.
    const float edge = std::atan(W / 2 / kFocal);
    for (int i = 0; i < 260; i++) {
        const float a = edge + (2 * kPi - 2 * edge) * hash(1000 + i);
        const float tone = hash(3000 + i);
        plot(a, static_cast<int>(-110 + 178 * hash(2000 + i)), tone < 0.7f ? White : tone < 0.87f ? LightBlue : Grey, id++);
    }
    // Many more come out at night, down to the horizon.
    for (int i = 0; i < 420; i++) {
        if (hash(5000 + i) >= day.night) continue;
        plot(2 * kPi * hash(6000 + i), static_cast<int>(-110 + 235 * hash(7000 + i)), hash(8000 + i) < 0.4f ? White : LightBlue, 700 + i);
    }
    // A shooting star now and then, somewhere in front of the camera.
    constexpr float kPeriod = 11.f, kDuration = 0.55f;
    const int n = static_cast<int>(time / kPeriod);
    const float t = (time - n * kPeriod) / kDuration;
    if (n > 0 && t < 1) {
        const float way = hash(n) < 0.5f ? -1.f : 1.f;
        for (int i = 0; i < 9; i++) {
            const float along = t * 60 - i * 2;
            if (along < 0) break;
            const int x = static_cast<int>(60 + 260 * hash(n + 90) + way * along * 1.6f) & ~1, y = static_cast<int>(6 + 14 * hash(n + 91) + along * 0.45f) + shift;
            if (x < 0 || x + 1 >= W || y < 0 || y > last) continue;
            f.px[static_cast<size_t>(y) * W + x] = f.px[static_cast<size_t>(y) * W + x + 1] = i < 3 ? White : i < 6 ? LightBlue : Grey;
        }
    }
}

// Screen column of something infinitely far away.
float columnOf(float azimuth, const Camera& cam) {
    const float a = wrapAngle(azimuth - cam.yaw);
    return std::fabs(a) < 1.2f ? W / 2 + kFocal * std::tan(a) : -1e4f;
}

void drawMoon(Frame& f, const Camera& cam, float azimuth, float row, int radius) {
    const float zoom = 17.f / radius;
    const int shift = static_cast<int>(std::lround(cam.pitch));
    const int cx = static_cast<int>(columnOf(azimuth, cam)) & ~1, cy = static_cast<int>(row) + shift;
    constexpr struct { float x, y, r; } kCraters[] = {{-6, -5, 4.5f}, {5, 3, 5.5f}, {-5, 8, 3}, {8, -7, 2.5f}, {-11, 2, 2}};
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius - 1; dx <= radius; dx += 2) {
            const int x = cx + dx, y = cy + dy;
            if (x < 0 || x + 1 >= W || y < 0 || y >= std::min(H, 154 + shift) || dx * dx + dy * dy > radius * radius) continue;
            const float mx = dx * zoom, my = dy * zoom;
            Color c = White;
            for (const auto& k : kCraters)
                if ((mx - k.x) * (mx - k.x) + (my - k.y) * (my - k.y) < k.r * k.r) c = LightBlue;
            if (c == White && mx + my > 15 && (y & 1)) c = LightBlue;
            f.px[static_cast<size_t>(y) * W + x] = f.px[static_cast<size_t>(y) * W + x + 1] = c;
        }
    }
}

void drawSun(Frame& f, const Camera& cam, float drop, float time) {
    const float cx = columnOf(0, cam);
    const int shift = static_cast<int>(std::lround(cam.pitch));
    const float slide = std::fmod(time * 0.12f, 1.f);
    const int sunk = static_cast<int>(std::lround(drop));
    for (int row = kSunTop; row + sunk < 154; row++) {
        const int y = row + sunk + shift;
        if (y < 0 || y >= H) continue;
        bool cut = row + sunk == 153;  // the bright line right above the horizon goes across the sun
        for (size_t i = 0; i + 1 < kStripeRow.size(); i++) {
            const float at = std::lerp(kStripeRow[i], kStripeRow[i + 1], slide);
            const float size = std::lerp(kStripeSize[i], kStripeSize[i + 1], slide);
            cut |= std::fabs(row - at) < size / 2;
        }
        if (cut) continue;
        const float dy = row + 0.5f - kSunRow;
        const float half = std::sqrt(std::max(0.f, kSunRadius * kSunRadius - dy * dy));
        const int x0 = std::max(0, static_cast<int>(std::lround(cx - half)));
        const int x1 = std::min(W, static_cast<int>(std::lround(cx + half)));
        const Color c = colorOf(kSun[static_cast<size_t>(row - kSunTop)]);
        for (int x = x0; x < x1; x++) f.px[static_cast<size_t>(y) * W + x] = c;
    }
}

// ---- City ------------------------------------------------------------------------------------

constexpr int kCityHeight = 78;  // rows, antennas included

// Color of the skyline at a column (0 = straight ahead) and a height above the horizon, or -1.
int cityAt(int column, int up, float time) {
    for (int depth = 0; depth < 2; depth++) {
        const int width = depth ? 16 : 12;
        const int block = static_cast<int>(std::floor(static_cast<float>(column) / width));
        const int seed = block * 13 + depth * 1000, inside = column - block * width;
        const float spread = std::fabs(column / 175.f);
        if (spread > 1 || inside >= width - (hash(seed) < 0.6f ? 2 : 0)) continue;
        const float height = (depth ? 20 + 46 * hash(seed + 1) : 8 + 28 * hash(seed + 1)) * (1 - 0.75f * spread * spread);
        const int top = static_cast<int>(height);
        if (up >= top) {
            const bool antenna = hash(seed + 2) > 0.62f && inside / 2 == width / 4 && up < top + 9;
            if (!antenna) continue;
            const bool blink = std::fmod(time + 2 * hash(seed + 3), 1.8f) < 0.9f;
            return up >= top + 7 && blink ? Red : Black;
        }
        const int wx = inside / 2, wy = up / 3;
        const bool pane = up % 3 == 1 && wx > 0 && wx < width / 2 - 1 && up < top - 1;
        // Someone switches a light on or off from time to time.
        const int id = seed * 977 + wx * 31 + wy * 57;
        if (pane && hash(id + static_cast<int>(time * 0.15f + 9 * hash(id))) > 0.52f) {
            const float tone = hash(seed + 4) * 0.6f + hash(id + 1) * 0.4f;
            return tone < 0.5f ? Lamp : tone < 0.72f ? Cyan : GridPink;
        }
        return depth ? Blue : Black;
    }
    return -1;
}

int cityColumn(int x, const Camera& cam) {
    return static_cast<int>(std::lround(kFocal * wrapAngle(std::atan((x + 1 - W / 2) / kFocal) + cam.yaw)));
}

void drawCity(Frame& f, const Camera& cam, float rise, float time) {
    if (rise <= 0) return;
    const int horizon = 154 + static_cast<int>(std::lround(cam.pitch)), sunk = static_cast<int>((1 - rise) * kCityHeight);
    for (int x = 0; x < W; x += 2) {
        const int column = cityColumn(x, cam);
        for (int up = 0; up + sunk < kCityHeight; up++) {
            const int y = horizon - 1 - up, c = cityAt(column, up + sunk, time);
            if (c >= 0 && y >= 0 && y < H) f.px[static_cast<size_t>(y) * W + x] = f.px[static_cast<size_t>(y) * W + x + 1] = static_cast<uint8_t>(c);
        }
    }
}

// Only the lights show in the water, stretched and shaken by the ripples.
void drawCityReflection(Frame& f, const Camera& cam, float rise, float time) {
    if (rise <= 0) return;
    const int horizon = 154 + static_cast<int>(std::lround(cam.pitch)), sunk = static_cast<int>((1 - rise) * kCityHeight);
    for (int below = 2; below < 52; below += 2) {
        const int y = horizon + below;
        if (y < 0 || y >= H) continue;
        const int sway = 2 * static_cast<int>(std::lround((0.6f + below * 0.03f) * std::sin(below * 0.9f + time * 2.4f)));
        for (int x = 0; x < W; x += 2) {
            const int c = cityAt(cityColumn(x + sway, cam), (below * 3 / 4) / 3 * 3 + 1 + sunk, time);
            if (hash(below * 31 + x / 6) < below / 60.f) continue;  // fainter towards the camera
            if (c >= Lamp || c == GridPink) f.px[static_cast<size_t>(y) * W + x] = f.px[static_cast<size_t>(y) * W + x + 1] = static_cast<uint8_t>(c);
        }
    }
}

}  // namespace

void drawSky(Frame& f, const Camera& cam, const Daylight& day, float time) {
    drawStars(f, cam, day, time);
    // By day the moon is right behind you when you look at the sun; at night it rises ahead.
    if (day.night < 1) drawMoon(f, cam, kPi, 62 + 110 * day.night, 17);
    if (day.moonRise > 0) drawMoon(f, cam, 0, 182 - 118 * day.moonRise, 25);
    drawSun(f, cam, day.sunDrop, time);
    drawCity(f, cam, day.city, time);
}

void drawWater(Frame& f, const Camera& cam, const Daylight& day, float time, float beat) {
    const float c = std::cos(cam.yaw), s = std::sin(cam.yaw);
    // The light that shines on the water: the sun or the moon ahead, or the moon behind.
    const float sunLeft = std::clamp(1 - day.sunDrop / 70, 0.f, 1.f);
    const bool ahead = c > 0, sunny = ahead && sunLeft > 0;
    const float shine = sunny ? sunLeft : 0.55f * (ahead ? day.moonRise : 1 - day.night);
    const float lightX = columnOf(ahead ? 0 : kPi, cam);
    const int shift = static_cast<int>(std::lround(cam.pitch));
    // Double the cells each time the camera gets about twice as high, or the grid would turn to noise.
    const float lod = std::exp2(std::max(0.f, std::floor(std::log2(cam.y) + 0.4f)));
    const float cellX = kCellX * lod, cellZ = kCellZ * lod, ripple = kRipple * lod;
    for (int y = std::max(0, 155 + shift); y < H; y++) {
        const float below = static_cast<float>(y - 154 - shift);
        const float z = kFocal * cam.y / below;  // distance ahead
        const float perPixel = cam.y / below;    // world size of a pixel at that distance
        const auto band = static_cast<size_t>(below);
        const Color base = band < kWater.size() ? colorOf(kWater[band]) : Black;

        // Sun reflection: thin glints far away, then lens-shaped ripples.
        float glintHalf = 0, glintX = lightX;
        if (band < kGlint.size()) {
            const float wobble = std::sin(time * 2.3f + band * 1.9f) - std::sin(band * 1.9f);
            glintHalf = kGlint[band] * (1.f + 0.12f * wobble);
        } else {
            const float q = (z + cam.z - kRipplePhase) / ripple + time * 0.45f;
            const float n = std::round(q), u = (q - n) / 0.27f;
            const int id = static_cast<int>(n) + 4000;
            if (std::fabs(u) < 1) glintHalf = (20 + 14 * hash(id)) * std::pow(1 - u * u, 0.7f);
            glintX += 14 * (hash(id + 77) - 0.5f) + 3 * std::sin(time * 1.1f + n * 2.1f);
        }
        glintHalf *= shine * (1.f + 0.35f * beat);
        const Color glint = !sunny ? (below < 31 ? White : LightBlue) : below < 31 ? Yellow : Pink;

        uint8_t* row = &f.px[static_cast<size_t>(y) * W];
        for (int x = 0; x < W; x += 2) {
            const float sx = static_cast<float>(x - W / 2);
            const float vx = sx * perPixel;
            const float wx = cam.x + vx * c + z * s, wz = cam.z - vx * s + z * c;
            // How much ground this pixel covers along each axis, so that lines never break up.
            const float rowX = std::fabs(vx * c + z * s) / below, rowZ = std::fabs(-vx * s + z * c) / below;
            const float coverX = std::max(2 * perPixel * std::fabs(c), rowX);
            const float coverZ = std::max(2 * perPixel * std::fabs(s), rowZ);

            Color col = std::fabs(x + 1 - glintX) < glintHalf ? glint : base;
            if (coverZ < 0.62f * cellZ) {
                const float d = distToLine(wz - kGridPhaseZ, cellZ);
                if (d < coverZ / 2 + kLineHalf / 2) col = GridPink;
                else if (below > 34 && d < coverZ * 1.5f + kLineHalf / 2) col = below < 55 && col == Black ? Blue : GridPurple;
            }
            if (below > 12 && coverX < 0.9f * cellX && distToLine(wx, cellX) < coverX / 2) {
                if (std::fabs(x + 1 - lightX) < 44 * shine) col = glint;
                else col = below > 65 ? GridPink : GridPurple;
            }
            row[x] = row[x + 1] = col;
        }
    }
    drawCityReflection(f, cam, day.city, time);
}
