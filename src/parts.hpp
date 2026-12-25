// The pieces of the scene, drawn in this order by renderScene().
#pragma once
#include "daylight.hpp"
#include "maths.hpp"
#include "raster.hpp"

// backdrop.cpp
void drawSky(Frame&, const Camera&, const Daylight&, float time);
void drawWater(Frame&, const Camera&, const Daylight&, float time, float beat);

// islands.cpp
void drawIslands(const Rasterizer&);
void drawLighthouseBeams(const Rasterizer&);

// wildlife.cpp
void drawBirds(const Rasterizer&);
void drawDolphins(const Rasterizer&, const Boat&);

// boat.cpp
void drawBoat(const Rasterizer&, const Boat&);
void drawWake(const Rasterizer&, const Boat&, std::span<const WakePoint>);
