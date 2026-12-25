#include "daylight.hpp"

#include <cmath>

#include "maths.hpp"

namespace {

//                         Black     White     Blue      Purple    Pink      Yellow    DarkRed   LightBlue Grey
//                         GridPink  GridPurple Lamp     Cyan      Red       Orange
constexpr Palette kSunset = {0x000000, 0xFFFFFF, 0x4337FF, 0xBB47F0, 0xEC84AC, 0xFFFF43, 0xB34370, 0x9088FF, 0x606060,
                             0xEC84AC, 0xBB47F0, 0xFFE87A, 0x5CF0FF, 0xFF3B4E, 0xFF9A3C};
constexpr Palette kDusk = {0x000000, 0xFFF4E0, 0x2A1FB0, 0x8A2BB8, 0xE8587E, 0xFF9A3C, 0x86204E, 0x7A70E8, 0x585068,
                           0xFF5FB4, 0xB03CF0, 0xFFE87A, 0x5CF0FF, 0xFF3B4E, 0xFF9A3C};
constexpr Palette kNight = {0x000000, 0xE4ECFF, 0x150F55, 0x2A1A86, 0x5A35C4, 0x9A6CFF, 0x2E2468, 0x86A8FF, 0x565C90,
                            0xFF4FD0, 0x8038FF, 0xFFE87A, 0x5CF0FF, 0xFF3B4E, 0xFF9A3C};
constexpr Palette kDawn = {0x000000, 0xFFFFFF, 0x3A58E8, 0xA07CF0, 0xFFA69C, 0xFFE890, 0xA04C80, 0xA8C0FF, 0x686C80,
                           0xFF94C0, 0xA868F0, 0xFFE87A, 0x5CF0FF, 0xFF3B4E, 0xFF9A3C};

struct Key { float at; const Palette* palette; };
constexpr Key kKeys[] = {{0, &kSunset},  {46, &kSunset}, {58, &kDusk},   {72, &kNight},
                         {114, &kNight}, {126, &kDawn},  {142, &kSunset}, {kDayLength, &kSunset}};

uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const float x = static_cast<float>((a >> shift) & 255), y = static_cast<float>((b >> shift) & 255);
        out |= static_cast<uint32_t>(std::lround(std::lerp(x, y, t))) << shift;
    }
    return out;
}

}  // namespace

Daylight daylightAt(float time) {
    const float t = std::fmod(time, kDayLength);
    Daylight d{};
    for (size_t i = 0; i + 1 < std::size(kKeys); i++) {
        if (t < kKeys[i].at || t > kKeys[i + 1].at) continue;
        const float along = (t - kKeys[i].at) / (kKeys[i + 1].at - kKeys[i].at);
        for (size_t c = 0; c < ColorCount; c++) d.palette[c] = mix((*kKeys[i].palette)[c], (*kKeys[i + 1].palette)[c], along);
        break;
    }
    d.night = smoothstep(52, 70, t) * (1 - smoothstep(114, 128, t));
    d.sunDrop = 84 * smoothstep(42, 64, t) * (1 - smoothstep(118, 140, t));
    d.moonRise = smoothstep(63, 80, t) * (1 - smoothstep(104, 119, t));
    d.city = smoothstep(56, 72, t) * (1 - smoothstep(108, 121, t));
    return d;
}
