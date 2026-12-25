#include "music.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kBpm = 100.f;
constexpr int kStepFrames = static_cast<int>(Music::kRate * 60 / kBpm / 4);  // a sixteenth note
constexpr int kStepsPerBar = 16, kBarsPerPart = 8;
constexpr float kDt = 1.f / Music::kRate;

// One chord per bar, as MIDI notes: Am F C G Am F Dm E.
constexpr int kChords[kBarsPerPart][3] = {{57, 60, 64}, {53, 57, 60}, {55, 60, 64}, {55, 59, 62},
                                          {57, 60, 64}, {53, 57, 60}, {53, 57, 62}, {52, 56, 59}};
constexpr int kRoots[kBarsPerPart] = {33, 29, 36, 31, 33, 29, 38, 28};

// Arpeggio over the chord notes (3 = first note, an octave up).
constexpr int kArp[kStepsPerBar] = {0, 1, 2, 3, 2, 1, 2, 3, 0, 1, 2, 3, 2, 3, 2, 1};

// Two leads, one entry per eighth note: MIDI note, 0 = hold, -1 = silence.
constexpr int kLeads[2][kBarsPerPart][8] = {
    {{76, 0, 0, 74, 72, 0, 69, 0}, {72, 0, 0, 69, 65, 0, 69, 0}, {67, 0, 0, 72, 76, 0, 0, 0}, {74, 0, 0, 0, 0, 0, 71, -1},
     {76, 0, 0, 79, 81, 0, 0, 0},  {81, 0, 79, 0, 77, 0, 72, 0}, {74, 0, 0, 77, 81, 0, 77, 0}, {76, 0, 0, 0, 71, 0, -1, -1}},
    {{72, 0, 76, 0, 81, 0, 0, 0},  {81, 0, 79, 77, 0, 0, 72, 0}, {79, 0, 76, 0, 72, 0, 0, 0},  {71, 0, 74, 0, 79, 0, 0, -1},
     {76, 0, 0, 72, 69, 0, 0, 0},  {77, 0, 76, 72, 0, 0, 69, 0}, {74, 0, 77, 0, 81, 0, 77, 0}, {80, 0, 0, 0, 83, 0, -1, -1}}};

// What plays, four bars at a time; after the intro it lasts exactly one day of the scene (kDayLength).
struct Mix {
    bool drums, bass;
    int lead;  // 0 = none, 1 or 2
    bool highArp;
};
constexpr Mix kSong[] = {
    {false, false, 0, false},  // intro
    {true, true, 0, false},  {true, true, 1, false},  {true, true, 1, false},  {true, true, 1, true},
    {true, true, 1, true},   {false, true, 0, true},  {false, false, 0, true}, {true, true, 0, true},
    {true, true, 2, false},  {true, true, 2, false},  {true, true, 2, true},   {true, true, 2, true},
    {false, true, 2, false}, {true, true, 0, false},  {true, true, 1, true},   {true, true, 1, true}};
constexpr int kSongLength = std::size(kSong), kLoopTo = 1;

const Mix& mixAt(int64_t bar) {
    auto part = bar / 4;
    if (part >= kSongLength) part = kLoopTo + (part - kLoopTo) % (kSongLength - kLoopTo);
    return kSong[part];
}

float hertz(int note) { return 440.f * std::exp2((note - 69) / 12.f); }

// Rounds off the jumps of a waveform, which would otherwise ring as harsh aliasing.
float smoothJump(float phase, float step) {
    if (phase < step) { const float t = phase / step; return t + t - t * t - 1; }
    if (phase > 1 - step) { const float t = (phase - 1) / step; return t * t + t + t + 1; }
    return 0;
}

float saw(float phase, float step) { return 2 * phase - 1 - smoothJump(phase, step); }

float pulse(float phase, float width, float step) {
    const float other = phase + 1 - width - std::floor(phase + 1 - width);
    return (phase < width ? 1.f : -1.f) + smoothJump(phase, step) - smoothJump(other, step) - (2 * width - 1);
}

float turn(float& phase, float freq) {
    phase += freq * kDt;
    phase -= std::floor(phase);
    return freq * kDt;
}

float decay(int age, float seconds) { return std::exp(-age * kDt / seconds); }

}  // namespace

void Music::step(int index) {
    const int64_t bar = index / kStepsPerBar;
    const int s = index % kStepsPerBar, chordAt = static_cast<int>(bar % kBarsPerPart);
    const int* chord = kChords[chordAt];
    const Mix& mix = mixAt(bar);

    const int a = kArp[s];
    arp_.freq = hertz((a == 3 ? chord[0] + 12 : chord[a]) + (mix.highArp ? 24 : 12));
    arp_.age = 0;

    if (s == 0)
        for (size_t i = 0; i < pad_.size(); i++) pad_[i].freq = hertz(chord[i / 3]) * (1 + 0.004f * (static_cast<int>(i % 3) - 1));

    bass_.held = mix.bass;
    if (mix.bass && s % 2 == 0) {
        bass_.freq = hertz(kRoots[chordAt] + (s % 4 == 2 ? 12 : 0));
        bass_.age = 0;
    }

    if (!mix.lead) lead_.held = false;
    if (mix.lead && s % 2 == 0) {
        const int note = kLeads[mix.lead - 1][chordAt][s / 2];
        if (note < 0) lead_.held = false;
        if (note > 0) {
            lead_.freq = hertz(note);
            lead_.age = 0;
            lead_.held = true;
        }
    }

    if (mix.drums) {
        if (s % 4 == 0) kickAge_ = 0, kickPhase_ = 0;
        if (s == 4 || s == 12) snareAge_ = 0;
        if (s % 4 == 2 || s == 15) hatAge_ = 0;
        // A short fill at the end of every fourth bar.
        if (bar % 4 == 3 && s >= 13) snareAge_ = 0;
    }
}

void Music::render(float* out, int frames) {
    const int echoDelay = kStepFrames * 3;
    for (int n = 0; n < frames; n++, frame_++) {
        if (frame_ % kStepFrames == 0) step(static_cast<int>(frame_ / kStepFrames));
        const float t = static_cast<float>(frame_ % (kRate * 600)) * kDt;

        // The noise generator of the chip: a 23-bit shift register.
        noise_ = ((noise_ << 1) | (((noise_ >> 22) ^ (noise_ >> 17)) & 1)) & 0x7FFFFF;
        const float noise = static_cast<float>(noise_ & 0xFFFF) / 32768.f - 1;

        // Everything ducks a little under the kick.
        const float duck = 1 - 0.45f * decay(kickAge_, 0.09f);

        float st = turn(arp_.phase, arp_.freq);
        const float arp = pulse(arp_.phase, 0.3f + 0.18f * std::sin(t * 0.9f), st) * decay(arp_.age++, 0.09f) * 0.16f;

        float pad[2] = {0, 0};
        for (size_t i = 0; i < pad_.size(); i++) {
            const float p = turn(pad_[i].phase, pad_[i].freq);
            const float v = saw(pad_[i].phase, p);
            pad[0] += v * (i % 3 == 0 ? 0.9f : 0.4f);
            pad[1] += v * (i % 3 == 2 ? 0.9f : 0.4f);
        }
        const float padCut = 0.05f + 0.035f * std::sin(t * 0.35f - 1);
        for (int c = 0; c < 2; c++) padLow_[c] += (pad[c] - padLow_[c]) * padCut;
        const float padGain = 0.085f * duck * std::min(1.f, t / 3);

        // Bass: sawtooth and square through a resonant filter that closes on each note.
        bass_.level += ((bass_.held ? 1.f : 0.f) - bass_.level) * 0.002f;
        st = turn(bass_.phase, bass_.freq);
        const float bassIn = saw(bass_.phase, st) * 0.6f + pulse(bass_.phase, 0.5f, st) * 0.4f;
        const float cut = 2 * std::sin(3.14159f * (170 + 1500 * decay(bass_.age, 0.1f)) * kDt);
        bassLow_ += cut * bassBand_;
        bassBand_ += cut * (bassIn - bassLow_ - 0.7f * bassBand_);
        const float bass = bassLow_ * bass_.level * decay(bass_.age++, 0.35f) * 0.42f * duck;

        // Lead: a pulse with vibrato that grows as the note holds.
        const float leadGoal = lead_.held ? 0.55f + 0.45f * decay(lead_.age, 0.25f) : 0.f;
        lead_.level += (leadGoal - lead_.level) * (lead_.held ? 0.004f : 0.0006f);
        const float vibrato = 1 + 0.006f * std::min(1.f, lead_.age * kDt * 2.5f) * std::sin(t * 34);
        st = turn(lead_.phase, lead_.freq * vibrato);
        const float lead = pulse(lead_.phase, 0.5f + 0.3f * std::sin(t * 1.7f), st) * lead_.level * 0.15f;
        lead_.age++;

        const float kickFreq = 46 + 190 * decay(kickAge_, 0.028f);
        turn(kickPhase_, kickFreq);
        const float kick = std::sin(2 * 3.14159f * kickPhase_) * decay(kickAge_++, 0.13f) * 0.75f;

        // Snare: noise cut short, like the gated reverbs of the time.
        const float gate = snareAge_ < kRate * 0.16f ? 1.f : decay(snareAge_ - static_cast<int>(kRate * 0.16f), 0.012f);
        turn(snarePhase_, 185);
        const float snare = (noise * 0.6f * (0.35f + 0.65f * decay(snareAge_, 0.05f)) +
                             std::sin(2 * 3.14159f * snarePhase_) * decay(snareAge_, 0.05f) * 0.5f) * gate * 0.34f;
        snareAge_++;

        const float hat = (noise - hatLast_) * decay(hatAge_++, 0.022f) * 0.06f;
        hatLast_ = noise;

        // Echo bouncing from side to side, fed by the arpeggio and the lead.
        const size_t read = static_cast<size_t>((echoPos_ - echoDelay + static_cast<int>(echo_[0].size())) % static_cast<int>(echo_[0].size()));
        const float left = echo_[0][read], right = echo_[1][read];
        echo_[0][static_cast<size_t>(echoPos_)] = (arp + lead) * 0.55f + right * 0.42f;
        echo_[1][static_cast<size_t>(echoPos_)] = left * 0.8f;
        echoPos_ = (echoPos_ + 1) % static_cast<int>(echo_[0].size());

        const float middle = bass + lead + kick + snare;
        out[n * 2] = 0.8f * std::tanh(1.1f * (middle + arp * 1.15f + hat * 0.7f + padLow_[0] * padGain + left * 0.7f));
        out[n * 2 + 1] = 0.8f * std::tanh(1.1f * (middle + arp * 0.85f + hat * 1.2f + padLow_[1] * padGain + right * 0.7f));
    }
}

float Music::beatAt(int64_t frame) {
    if (frame < 0) return 0;
    constexpr int kBeat = kStepFrames * 4;
    if (!mixAt(frame / (kBeat * 4)).drums) return 0;
    return std::exp(-static_cast<float>(frame % kBeat) / (Music::kRate * 0.13f));
}
