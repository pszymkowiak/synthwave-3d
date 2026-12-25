// Moves the boat and the camera behind it: by hand, or on an automatic cruise between the islands.
#pragma once
#include "scene.hpp"

struct Controls {
    float throttle = 0, strafe = 0;  // -1 to 1
};

struct View {
    float x = 0, z = 12;           // the boat; the camera orbits around it
    float yaw = 0, pitch = 0;      // where the camera looks
    float height = 1;
    float speed = 1.1f;            // world units per second along the channel
    float time = 0;
    bool touring = true;
    float tourTime = 0;
    float yawGoal = 0;             // smoothed target, so that turns start and end gently
    float drift = 0;               // sideways speed, smoothed
    std::vector<WakePoint> wake;   // oldest first
};

constexpr float kMinHeight = 0.35f, kMaxHeight = 30.f, kMaxPitch = 75.f, kMaxSpeed = 60.f;

void startTour(View&);
void advance(View&, const Controls&, float dt);

// What there is to draw. At time 0 it is exactly the original picture.
World worldOf(const View&, float beat = 0);
