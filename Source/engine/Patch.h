// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - voice engine
// One Patch describes one part (Upper or Lower), modelled on the Jupiter-8 panel.
// This file has no JUCE dependency so it can be shared with the hardware firmware.
#pragma once

namespace saturn
{

enum class Vco1Wave { Triangle = 0, Saw, Pulse, Square };
enum class Vco2Wave { Sine = 0, Saw, Pulse, Noise };
enum class ModTarget { Vco1 = 0, Both, Vco2 };
enum class PwmSource { Lfo = 0, Manual, Env1 };
enum class LfoWave { Triangle = 0, Saw, Square, Random };
enum class EnvSelect { Env1 = 0, Env2 };

struct Adsr
{
    float attack  = 0.005f; // seconds
    float decay   = 0.5f;   // seconds
    float sustain = 0.7f;   // 0..1
    float release = 0.4f;   // seconds
    bool keyFollow = false; // shorter times for higher notes
};

struct Patch
{
    // LFO (one per part, like the Jupiter-8's global LFO)
    LfoWave lfoWave = LfoWave::Triangle;
    float lfoRate   = 5.0f;  // Hz, 0.05..40
    float lfoDelay  = 0.0f;  // seconds, 0..4

    // VCO modulator
    float vcoLfoMod = 0.0f;  // 0..1, up to +-1 octave
    float vcoEnvMod = 0.0f;  // 0..1, ENV-1 to pitch, up to +4 octaves
    ModTarget modTarget = ModTarget::Both;
    float pwmAmount = 0.0f;  // 0..1
    PwmSource pwmSource = PwmSource::Manual;

    // VCO-1
    Vco1Wave vco1Wave = Vco1Wave::Saw;
    int vco1Range     = 1;   // 0=16', 1=8', 2=4', 3=2'
    float crossMod    = 0.0f; // 0..1, VCO-2 -> VCO-1 exponential FM

    // VCO-2
    Vco2Wave vco2Wave = Vco2Wave::Saw;
    int vco2Range     = 1;   // 0=16', 1=8', 2=4', 3=2'
    float vco2Fine    = 0.0f; // cents, -50..+50
    bool vco2LowFreq  = false;
    bool sync         = false; // VCO-1 leads, VCO-2 follows

    // Mixer
    float mix = 0.5f;        // 0 = VCO-1 only, 1 = VCO-2 only

    // Filters
    float hpfCutoff  = 0.0f; // 0..1
    float vcfCutoff  = 0.6f; // 0..1
    float resonance  = 0.2f; // 0..1, self-oscillates near 1
    bool slope24     = true; // false = 12 dB/oct, true = 24 dB/oct
    float vcfEnvMod  = 0.3f; // 0..1
    EnvSelect vcfEnv = EnvSelect::Env1;
    float vcfLfoMod  = 0.0f; // 0..1
    float keyFollow  = 1.0f; // 0..1.2

    // VCA
    float vcaLevel  = 0.8f;  // 0..1
    int vcaLfoMod   = 0;     // 0..3

    // Envelopes (ENV-2 always drives the VCA, as on the Jupiter-8)
    Adsr env1;
    Adsr env2;
    bool env1Invert = false;
};

} // namespace saturn
