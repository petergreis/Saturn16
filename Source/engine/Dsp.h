// Saturn 16 - small DSP building blocks (no JUCE dependency)
#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>

namespace saturn
{

constexpr float kPi = 3.14159265358979f;

inline float clamp01 (float x) { return std::min (1.0f, std::max (0.0f, x)); }

// Fast tanh-like soft clipper, used for analog-style saturation.
inline float softClip (float x)
{
    x = std::min (3.0f, std::max (-3.0f, x));
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

// Tiny deterministic random generator (xorshift), safe on the audio thread.
struct Rng
{
    uint32_t state = 0x12345678u;
    explicit Rng (uint32_t seed = 0x12345678u) : state (seed ? seed : 1u) {}
    uint32_t next() { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
    float bipolar() { return (float) next() * (2.0f / 4294967295.0f) - 1.0f; } // -1..1
};

// PolyBLEP residual for band-limited steps.
inline float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt;          return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// One oscillator core. Produces all waveforms from one phase so sync is easy.
struct OscCore
{
    float phase = 0.0f;   // 0..1
    float triState = 0.0f;

    // Advances the phase. Returns true when the phase wrapped (used to drive sync).
    bool advance (float dt)
    {
        phase += dt;
        if (phase >= 1.0f) { phase -= 1.0f; return true; }
        return false;
    }

    void reset (float newPhase = 0.0f) { phase = newPhase; }

    float saw (float dt) const   { return 2.0f * phase - 1.0f - polyBlep (phase, dt); }

    float pulse (float dt, float width) const
    {
        width = std::min (0.95f, std::max (0.05f, width));
        float v = phase < width ? 1.0f : -1.0f;
        v += polyBlep (phase, dt);
        float t2 = phase - width; if (t2 < 0.0f) t2 += 1.0f;
        v -= polyBlep (t2, dt);
        return v;
    }

    float triangle() const       { return 1.0f - 4.0f * std::fabs (phase - 0.5f); }
    float sine() const           { return std::sin (2.0f * kPi * phase); }
};

// Zero-delay-feedback one-pole stage (lowpass output, highpass = input - lowpass).
struct OnePole
{
    float s = 0.0f;
    float process (float x, float g) // g = tan(pi*fc/fs)
    {
        const float G = g / (1.0f + g);
        const float v = (x - s) * G;
        const float lp = v + s;
        s = lp + v;
        return lp;
    }
    void reset() { s = 0.0f; }
};

// IR3109-style filter: four cascaded OTA one-pole stages with global resonance feedback.
// 12 dB/oct is taken from stage 2 and 24 dB/oct from stage 4, as on the Jupiter-8.
// This is a first approximation; voicing it against a real IR3109/AS3109 is a later task.
struct Ir3109Filter
{
    OnePole st[4];
    float last = 0.0f;

    float process (float x, float g, float res, bool slope24)
    {
        const float k = res * 4.2f;                    // feedback gain, self-oscillates near 4
        const float fb = slope24 ? last : 0.6f * last; // 2-pole tap needs less feedback
        float u = softClip (x - k * fb);
        const float y1 = st[0].process (u, g);
        const float y2 = st[1].process (softClip (y1), g);
        const float y3 = st[2].process (y2, g);
        const float y4 = st[3].process (y3, g);
        last = slope24 ? y4 : y2;
        // Gain compensation so resonance doesn't thin the sound too much.
        return last * (1.0f + 0.5f * k);
    }

    void reset() { for (auto& s : st) s.reset(); last = 0.0f; }
};

// Analog-style ADSR: RC-shaped curves, like the Jupiter's envelope chips.
struct Envelope
{
    enum class Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Stage::Idle;
    float value = 0.0f;

    void gateOn()  { stage = Stage::Attack; }
    void gateOff() { if (stage != Stage::Idle) stage = Stage::Release; }
    void reset()   { stage = Stage::Idle; value = 0.0f; }
    bool active() const { return stage != Stage::Idle; }

    static float coef (float seconds, float sampleRate)
    {
        seconds = std::max (0.0005f, seconds);
        return 1.0f - std::exp (-1.0f / (seconds * sampleRate * 0.3f));
    }

    float process (float a, float d, float s, float r, float sampleRate)
    {
        switch (stage)
        {
            case Stage::Attack:
                value += (1.3f - value) * coef (a, sampleRate); // overshoot target like an RC attack
                if (value >= 1.0f) { value = 1.0f; stage = Stage::Decay; }
                break;
            case Stage::Decay:
                value += (s - value) * coef (d, sampleRate);
                if (std::fabs (value - s) < 1.0e-4f) stage = Stage::Sustain;
                break;
            case Stage::Sustain:
                value = s;
                break;
            case Stage::Release:
                value += (0.0f - value) * coef (r, sampleRate);
                if (value < 1.0e-5f) { value = 0.0f; stage = Stage::Idle; }
                break;
            case Stage::Idle:
                break;
        }
        return value;
    }
};

} // namespace saturn
