// A small synthesizer in the spirit of the C64 sound chip, and the tune it plays.
// No SDL in here: it only fills a buffer of samples.
#pragma once
#include <array>
#include <cstdint>

class Music {
public:
    static constexpr int kRate = 44100;

    // Interleaved stereo.
    void render(float* out, int frames);

    // 1 on a kick drum, falling to 0 before the next one, at the given frame of the tune.
    static float beatAt(int64_t frame);

private:
    struct Voice {
        float phase = 0, freq = 0, level = 0;
        int age = 0;  // samples since the note started
        bool held = false;
    };
    void step(int index);

    int64_t frame_ = 0;
    Voice arp_, bass_, lead_;
    std::array<Voice, 9> pad_;  // three detuned voices per chord note
    int kickAge_ = 1 << 30, snareAge_ = 1 << 30, hatAge_ = 1 << 30;
    float kickPhase_ = 0, snarePhase_ = 0;
    uint32_t noise_ = 0x7FFFF8;
    float bassLow_ = 0, bassBand_ = 0, padLow_[2] = {0, 0}, hatLast_ = 0;
    std::array<float, 32768> echo_[2] = {};
    int echoPos_ = 0;
};
