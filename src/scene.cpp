#include "scene.hpp"

#include <algorithm>
#include <cmath>

#include "parts.hpp"

namespace {

// Solid objects are made of pixels two screen pixels wide.
void put(Frame& frame, int x, int y, uint8_t color) {
    uint8_t* p = &frame.px[static_cast<size_t>(y) * W + static_cast<size_t>(x) * 2];
    p[0] = p[1] = color;
}

}  // namespace

void renderScene(Frame& frame, const World& world) {
    static Layer layer;
    const Camera& cam = world.cam;
    const float time = world.time;
    const Daylight day = daylightAt(time);
    frame.palette = day.palette;

    drawSky(frame, cam, day, time);
    drawWater(frame, cam, day, time, world.beat);

    // Reflections: every other row, broken up by the ripples, and only for what is close enough.
    layer.clear();
    const Rasterizer mirror{layer, cam, time, day.night, true};
    drawIslands(mirror);
    drawDolphins(mirror, world.boat);
    drawBoat(mirror, world.boat);
    for (int y = 0; y < H; y += 2) {
        const int sway = static_cast<int>(std::lround(1.6f * std::sin(y * 0.7f + time * 2.6f)));
        for (int x = 0; x < W / 2; x++) {
            const size_t i = static_cast<size_t>(y) * (W / 2) + static_cast<size_t>(std::clamp(x + sway, 0, W / 2 - 1));
            if (layer.color[i] != Layer::kEmpty && layer.nearness[i] > 1 / 200.f) put(frame, x, y, layer.color[i]);
        }
    }

    layer.clear();
    const Rasterizer solid{layer, cam, time, day.night};
    drawWake(solid, world.boat, world.wake);
    drawIslands(solid);
    drawBirds(solid);
    drawDolphins(solid, world.boat);
    drawBoat(solid, world.boat);
    drawLighthouseBeams(solid);  // last: see-through
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W / 2; x++)
            if (const uint8_t c = layer.color[static_cast<size_t>(y) * (W / 2) + static_cast<size_t>(x)]; c != Layer::kEmpty)
                put(frame, x, y, c);
}
