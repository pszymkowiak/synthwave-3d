#include "tour.hpp"

#include "maths.hpp"

namespace {

// How long the original picture stays still before the cruise starts, and how long it takes to speed up.
constexpr float kHold = 5.f, kSpeedUp = 7.f;
constexpr float kDriftSpeed = 1.1f, kCruiseSpeed = 34.f;

// Distance from the camera to the boat: further back when higher up, to keep it in the picture.
float followDistance(float height) {
    const float up = std::max(0.f, height - 1);
    return 12 + 2.6f * up + 0.05f * up * up;
}

constexpr float kArriveFrom = 4.f, kArriveTo = 8.f;  // the boat comes from behind the camera
constexpr float kWakeStep = 1.f;
constexpr size_t kWakeLength = 80;

void ease(float& value, float goal, float rate, float dt) { value += (goal - value) * (1 - std::exp(-dt * rate)); }

void steer(View& v, float dt) {
    v.tourTime += dt;
    const float underway = smoothstep(kHold, kHold + kSpeedUp, v.tourTime);
    const float z = v.z - followDistance(v.height);

    // Look at one island of each pair, left and right in turn, until it is well behind.
    const int pair = firstPairAfter(z - 110);
    const int side = pair % 2;
    const Island isle = islandAt(pair, side);
    const float dx = isle.x - v.x, dz = isle.z - z;
    const float interest = underway * smoothstep(260, 120, dz) * smoothstep(-85, -5, dz);
    const float approach = underway * smoothstep(420, 160, dz) * smoothstep(-105, 0, dz);

    ease(v.speed, std::lerp(kDriftSpeed, kCruiseSpeed, underway) * (1 - 0.5f * interest), 0.9f, dt);
    // Weave a little on the way.
    const float weave = 9 * std::sin(v.tourTime * 0.5f) * (1 - approach) * underway;
    ease(v.x, (side ? 1.f : -1.f) * 45 * approach + weave, 0.6f, dt);
    const float cruiseHeight = 4.6f + 2.4f * std::sin(v.tourTime * 0.21f);
    ease(v.height, std::lerp(1.f, std::lerp(cruiseHeight, 3.2f, approach), underway), 0.5f, dt);
    ease(v.yawGoal, interest * std::atan2(dx, dz), 1.4f, dt);
    ease(v.yaw, v.yawGoal, 1.4f, dt);
    ease(v.pitch, 14 * interest, 0.8f, dt);
}

// Slide along the shore rather than sail over an island.
void keepOffLand(View& v) {
    constexpr float kMargin = 6;
    const int next = firstPairAfter(v.z);
    for (int pair = std::max(0, next - 1); pair <= next; pair++) {
        for (int side = 0; side < 2; side++) {
            const Island isle = islandAt(pair, side);
            const float dz = (v.z - isle.z) / (isle.radiusZ + kMargin);
            if (std::fabs(dz) >= 1) continue;
            const float shore = std::fabs(isle.x) - (isle.radiusX + kMargin) * std::sqrt(1 - dz * dz);
            v.x = side ? std::min(v.x, shore) : std::max(v.x, -shore);
        }
    }
}

// Offset of the boat while it overtakes the camera at the beginning.
Vec3 arrival(float time) {
    const float left = 1 - smoothstep(kArriveFrom, kArriveTo, time);
    return {11 * left, 0, -26 * left};
}

}  // namespace

void startTour(View& v) {
    v.touring = true;
    v.tourTime = 0;
    v.yawGoal = v.yaw;
}

void advance(View& v, const Controls& controls, float dt) {
    if (dt <= 0) return;
    const float before = v.x;
    if (controls.throttle != 0 || controls.strafe != 0) v.touring = false;
    if (v.touring) {
        steer(v, dt);
    } else {
        v.speed = std::clamp(v.speed + controls.throttle * dt * (4 + v.speed), 0.f, kMaxSpeed);
        v.x = std::clamp(v.x + controls.strafe * dt * (3 + v.speed * 0.6f), -110.f, 110.f);
        keepOffLand(v);
    }
    ease(v.drift, (v.x - before) / dt, 5, dt);
    v.time += dt;
    v.z += v.speed * dt;

    const Vec3 offset = arrival(v.time);
    const WakePoint here{v.x + offset.x, v.z + offset.z, 0.25f + 0.75f * smoothstep(1, 24, v.speed)};
    const float dx = v.wake.empty() ? 1e9f : here.x - v.wake.back().x, dz = v.wake.empty() ? 0 : here.z - v.wake.back().z;
    if (dx * dx + dz * dz > kWakeStep * kWakeStep) {
        if (v.wake.size() >= kWakeLength) v.wake.erase(v.wake.begin());
        v.wake.push_back(here);
    }
}

World worldOf(const View& v, float beat) {
    const float t = v.time;
    World world;
    const float back = followDistance(v.height);
    world.time = t;
    world.beat = beat;
    // The camera rocks a little, as if it were on a boat too; no offset at time 0.
    world.cam = {v.x - back * std::sin(v.yaw) + 0.25f * std::sin(t * 0.23f), v.height * (1 + 0.05f * std::sin(t * 0.6f)),
                 v.z - back * std::cos(v.yaw), v.yaw, v.pitch};

    const Vec3 offset = arrival(t);
    const float fast = smoothstep(2, 34, v.speed);
    world.boat.x = v.x + offset.x;
    world.boat.z = v.z + offset.z;
    world.boat.present = t > kArriveFrom;
    world.boat.speed = v.speed;
    world.boat.heading = std::atan2(v.drift, std::max(6.f, v.speed));
    world.boat.roll = std::clamp(-0.018f * v.drift, -0.3f, 0.3f) + 0.04f * std::sin(t * 1.3f);
    world.boat.pitch = 0.1f * fast + 0.03f * std::sin(t * 1.9f) + 0.025f * fast * std::sin(t * 7.3f);
    world.boat.lift = 0.05f + 0.12f * fast + 0.05f * std::sin(t * 1.9f + 1) + 0.05f * fast * std::sin(t * 7.3f + 1);
    world.wake = v.wake;
    return world;
}
