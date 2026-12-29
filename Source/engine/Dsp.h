// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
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

    // Triangle with the slight even-harmonic asymmetry of an analog core
    // (2nd harmonic about -23 dB, as measured on the Jup-8 V).
    float triangle() const
    {
        return 1.0f - 4.0f * std::fabs (phase - 0.5f) + 0.058f * std::sin (4.0f * kPi * phase);
    }

    // Sine shaped from the triangle: lower level (0.84) with 2nd/3rd harmonics at about
    // -34 / -30 dB, as measured.
    float sine() const
    {
        const float w = 2.0f * kPi * phase;
        return 0.84f * (std::sin (w) + 0.020f * std::sin (2.0f * w) + 0.022f * std::sin (3.0f * w));
    }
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
// Voiced against Arturia Jup-8 V measurements (tools/voicing):
//  * resonance feedback always comes from stage 4; the 12 dB/oct mode only taps stage 2
//    (both modes self-oscillate at the same pitch, as measured)
//  * feedback gain k = 4.5 * res^0.98, fitted to the resonance peak height with noise input
//    (Jup-8 V: +12 dB at 0.5, +26 dB at 0.85, self-oscillation from about 0.9)
//  * input gain rises with resonance by (1 + 0.13 k), so the passband drops about 7 dB at
//    res 0.5 and 9-10 dB at high resonance, as measured
// Each OTA stage saturates its input (tanh-like), giving smooth overdrive and bounded
// self-oscillation. Run at 2x oversampling the one-sample feedback delay stays small.
struct Ir3109Filter
{
    OnePole st[4];
    float last = 0.0f;        // stage-4 output (feedback source)
    float drive = 0.5f;       // OTA input drive: nearly linear at normal levels
    float fbDrive = 1.0f;     // feedback saturation: bounds self-oscillation

    static inline float kScale = 4.5f, kExp = 0.98f, comp = 0.13f;   // tuning (tools/voicing)
    static float feedbackGain (float res) { return kScale * std::pow (clamp01 (res), kExp); }

    float process (float x, float g, float res, bool slope24)
    {
        const float k = feedbackGain (res);
        const float in = x * (1.0f + comp * k);
        const float fb = softClip (fbDrive * last) / fbDrive;
        const float u = softClip (drive * (in - k * fb)) / drive;

        const float y1 = st[0].process (u, g);
        const float y2 = st[1].process (softClip (drive * y1) / drive, g);
        const float y3 = st[2].process (softClip (drive * y2) / drive, g);
        const float y4 = st[3].process (y3, g);
        last = y4;
        return slope24 ? y4 : y2;
    }

    // Cutoff knob law in octaves above 20 Hz (fitted to the Jup-8 V self-oscillation pitch:
    // 0.3 -> 166 Hz, 0.5 -> 580 Hz, 0.8 -> 4.2 kHz; about 9.5 octaves over the knob; within
    // 20 cents of it from 0.2 to 0.8).
    static float knobOctaves (float knob) { return ((-2.1296f * knob + 5.2786f) * knob + 5.8801f) * knob + 0.8956f; }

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

// Analog-style ADSR, voiced against Jup-8 V measurements:
//  * attack: RC charge aimed at 1.5x the peak, reaching the peak at the set time
//  * decay: exponential towards the sustain level, time constant = set time / 8.7
//  * release: exponential towards zero, time constant = set time / 5.6
struct Envelope
{
    enum class Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Stage::Idle;
    float value = 0.0f;

    static constexpr float kAttackTarget = 1.5f;

    void gateOn()  { stage = Stage::Attack; }
    void gateOff() { if (stage != Stage::Idle) stage = Stage::Release; }
    void reset()   { stage = Stage::Idle; value = 0.0f; }
    bool active() const { return stage != Stage::Idle; }

    static float coefForTau (float tauSeconds, float sampleRate)
    {
        return 1.0f - std::exp (-1.0f / (std::max (1.0e-5f, tauSeconds) * sampleRate));
    }

    float process (float a, float d, float s, float r, float sampleRate)
    {
        switch (stage)
        {
            case Stage::Attack:
                // time to go from 0 to 1 when aiming at 1.5 is tau * ln(3)
                value += (kAttackTarget - value) * coefForTau (std::max (0.0005f, a) / 1.0986f, sampleRate);
                if (value >= 1.0f) { value = 1.0f; stage = Stage::Decay; }
                break;
            case Stage::Decay:
                value += (s - value) * coefForTau (std::max (0.001f, d) / 8.7f, sampleRate);
                if (std::fabs (value - s) < 1.0e-4f) stage = Stage::Sustain;
                break;
            case Stage::Sustain:
                value = s;
                break;
            case Stage::Release:
                value += (0.0f - value) * coefForTau (std::max (0.001f, r) / 5.6f, sampleRate);
                if (value < 1.0e-5f) { value = 0.0f; stage = Stage::Idle; }
                break;
            case Stage::Idle:
                break;
        }
        return value;
    }
};

} // namespace saturn
