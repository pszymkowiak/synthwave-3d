// The time of day: sunset, dusk, night, dawn, and back to the sunset of the original picture.
#pragma once
#include "scene.hpp"

struct Daylight {
    Palette palette;
    float night;     // 0 to 1
    float sunDrop;   // how far the sun has sunk, in rows
    float moonRise;  // 0 below the horizon, 1 at its place ahead
    float city;      // 0 hidden, 1 fully above the horizon
};

constexpr float kDayLength = 153.6f;  // seconds, 64 bars of the tune

Daylight daylightAt(float time);
