// Software 3D renderer for the scene. No SDL in here: it only fills a buffer of palette indices.
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>

constexpr int W = 384, H = 236;      // C64 screen with open borders
constexpr float kHorizon = 154.5f;   // horizon row when the camera is level
constexpr float kFocal = 250.f;      // focal length in pixels (75 degrees wide)
constexpr float kIslandZ = 250.f;    // first islands: 1 world unit = 1 pixel there

enum Color : uint8_t {
    Black, White, Blue, Purple, Pink, Yellow, DarkRed, LightBlue, Grey,  // the original picture
    GridPink, GridPurple,                                                // same by day, neon at night
    Lamp, Cyan, Red, Orange,                                             // lights: do not follow the daylight
    ColorCount
};
using Palette = std::array<uint32_t, ColorCount>;  // 0xRRGGBB

struct Vec3 { float x = 0, y = 0, z = 0; };

struct Camera {
    float x = 0, y = 1, z = 0;  // y = height above the water
    float yaw = 0;              // radians
    float pitch = 0;            // horizon shift in pixels, so raster bars stay horizontal
};

struct Frame {
    std::array<uint8_t, W * H> px;
    Palette palette;
};

struct Boat {
    float x = 0, z = 0, lift = 0;
    float heading = 0, roll = 0, pitch = 0;  // radians
    float speed = 0;
    bool present = false;
};
struct WakePoint { float x, z, strength; };

struct World {
    Camera cam;
    float time = 0;
    float beat = 0;  // 1 on a kick drum, falling to 0; makes the glints swell
    Boat boat;
    std::span<const WakePoint> wake;  // oldest first
};

struct Island { float x, z, radiusX, radiusZ, height; };

// Islands come in pairs, one on each side (0 = left, 1 = right) of a channel along the z axis.
// Pair 0 is the one of the original picture.
Island islandAt(int pair, int side);
int firstPairAfter(float z);
float pairZ(int pair);

void renderScene(Frame&, const World&);
