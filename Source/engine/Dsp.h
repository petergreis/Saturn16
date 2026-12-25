// Saturn 16 - small DSP building blocks (no JUCE dependency)
#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>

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
// Each OTA stage saturates its input (tanh-like), which gives the Roland filter its smooth
// overdrive and keeps self-oscillation bounded. 12 dB/oct is taken from stage 2 and
// 24 dB/oct from stage 4, as on the Jupiter-8.
// The feedback uses the previous output sample; run at 2x oversampling that delay is small
// enough for stable, well-tuned resonance up to about 0.45 of the oversampled Nyquist.
// Voicing against a real IR3109/AS3109 is still to do (needs reference recordings).
struct Ir3109Filter
{
    OnePole st[4];
    float last = 0.0f;
    float drive = 1.4f;       // OTA input drive

    float process (float x, float g, float res, bool slope24)
    {
        // Resonance: 4-pole needs k ~= 4 to oscillate, 2-pole tap needs less.
        const float k = slope24 ? res * 4.3f : res * 2.1f;

        // Compensate the bass loss that resonance feedback causes (like the JP-8's
        // resonance-dependent input gain), so turning up resonance doesn't thin the sound.
        const float in = x * (1.0f + 0.45f * k);
        float u = softClip (drive * (in - k * last)) / drive;

        const float y1 = st[0].process (u, g);
        const float y2 = st[1].process (softClip (drive * y1) / drive, g);
        float out = y2;
        if (slope24)
        {
            const float y3 = st[2].process (softClip (drive * y2) / drive, g);
            out = st[3].process (y3, g);
        }
        last = out;
        return out;
    }

    void reset() { for (auto& s : st) s.reset(); last = 0.0f; }
};

// Polyphase half-band decimator: takes 2 input samples, returns 1 output sample.
// 31-tap windowed-sinc design; about 80 dB stopband rejection above 0.75 of the
// output Nyquist, flat to about 18 kHz at 48 kHz output.
class HalfbandDecimator
{
public:
    HalfbandDecimator()
    {
        constexpr int N = kTaps;
        const int centre = N / 2;
        float sum = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            const int n = i - centre;
            const float sinc = (n == 0) ? 0.5f : std::sin (kPi * 0.5f * (float) n) / (kPi * (float) n);
            // Blackman-Harris window
            const float a = 2.0f * kPi * (float) i / (float) (N - 1);
            const float w = 0.35875f - 0.48829f * std::cos (a) + 0.14128f * std::cos (2.0f * a) - 0.01168f * std::cos (3.0f * a);
            coeffs[(size_t) i] = sinc * w;
            sum += coeffs[(size_t) i];
        }
        for (auto& c : coeffs) c /= sum;
        reset();
    }

    void reset() { history.fill (0.0f); pos = 0; }

    float process (float a, float b)
    {
        push (a);
        push (b);
        float acc = 0.0f;
        for (int i = 0; i < kTaps; ++i)
            acc += coeffs[(size_t) i] * history[(size_t) ((pos - 1 - i) & kMask)];
        return acc;
    }

private:
    static constexpr int kTaps = 31;
    static constexpr int kMask = 63;
    void push (float v) { history[(size_t) (pos & kMask)] = v; ++pos; }

    std::array<float, kTaps> coeffs {};
    std::array<float, 64> history {};
    int pos = 0;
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
