// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - plugin parameter table.
// Every part (Upper, Lower) gets one copy of each per-part parameter,
// with an id prefix of "u_" or "l_".
#pragma once

#include <cmath>
#include "engine/Patch.h"

namespace saturn
{

enum class Kind { Float, Choice, Bool, Int };

struct ParamDesc
{
    const char* id;
    const char* name;
    Kind kind;
    float min, max, def;
    float skewCentre;     // 0 = linear; otherwise the value at the middle of the knob
    const char* choices;  // "A|B|C" for Choice
};

// Order matters: index P::xxx into kPartParams.
namespace P
{
    enum Index
    {
        lfoWave, lfoRate, lfoDelay,
        vcoLfoMod, vcoEnvMod, modTarget, pwmAmount, pwmSource,
        vco1Wave, vco1Range, crossMod,
        vco2Wave, vco2Range, vco2Fine, vco2LowFreq, sync,
        mix,
        hpfCutoff,
        vcfCutoff, resonance, slope24, vcfEnvMod, vcfEnv, vcfLfoMod, keyFollow,
        vcaLevel, vcaLfoMod,
        env1Attack, env1Decay, env1Sustain, env1Release, env1KeyFollow, env1Invert,
        env2Attack, env2Decay, env2Sustain, env2Release, env2KeyFollow,
        count
    };
}

inline constexpr ParamDesc kPartParams[P::count] =
{
    { "lfoWave",     "LFO Wave",          Kind::Choice, 0, 3, 0, 0, "Triangle|Saw|Square|Random" },
    { "lfoRate",     "LFO Rate",          Kind::Float,  0.05f, 40.0f, 5.0f, 4.0f, nullptr },
    { "lfoDelay",    "LFO Delay",         Kind::Float,  0.0f, 4.0f, 0.0f, 1.0f, nullptr },

    { "vcoLfoMod",   "VCO LFO Mod",       Kind::Float,  0, 1, 0, 0.2f, nullptr },
    { "vcoEnvMod",   "VCO ENV Mod",       Kind::Float,  0, 1, 0, 0.2f, nullptr },
    { "modTarget",   "VCO Mod Target",    Kind::Choice, 0, 2, 1, 0, "VCO-1|Both|VCO-2" },
    { "pwmAmount",   "Pulse Width Mod",   Kind::Float,  0, 1, 0, 0, nullptr },
    { "pwmSource",   "PWM Source",        Kind::Choice, 0, 2, 1, 0, "LFO|Manual|ENV-1" },

    { "vco1Wave",    "VCO-1 Wave",        Kind::Choice, 0, 3, 1, 0, "Triangle|Saw|Pulse|Square" },
    { "vco1Range",   "VCO-1 Range",       Kind::Choice, 0, 3, 1, 0, "16'|8'|4'|2'" },
    { "crossMod",    "Cross Mod",         Kind::Float,  0, 1, 0, 0.25f, nullptr },

    { "vco2Wave",    "VCO-2 Wave",        Kind::Choice, 0, 3, 1, 0, "Sine|Saw|Pulse|Noise" },
    { "vco2Range",   "VCO-2 Range",       Kind::Choice, 0, 3, 1, 0, "16'|8'|4'|2'" },
    { "vco2Fine",    "VCO-2 Fine Tune",   Kind::Float,  -50, 50, 0, 0, nullptr },
    { "vco2LowFreq", "VCO-2 Low Freq",    Kind::Bool,   0, 1, 0, 0, nullptr },
    { "sync",        "Sync",              Kind::Bool,   0, 1, 0, 0, nullptr },

    { "mix",         "Source Mix",        Kind::Float,  0, 1, 0.5f, 0, nullptr },

    { "hpfCutoff",   "HPF Cutoff",        Kind::Float,  0, 1, 0, 0, nullptr },

    { "vcfCutoff",   "VCF Cutoff",        Kind::Float,  0, 1, 0.6f, 0, nullptr },
    { "resonance",   "VCF Resonance",     Kind::Float,  0, 1, 0.2f, 0, nullptr },
    { "slope24",     "VCF 24 dB Slope",   Kind::Bool,   0, 1, 1, 0, nullptr },
    { "vcfEnvMod",   "VCF ENV Mod",       Kind::Float,  0, 1, 0.3f, 0, nullptr },
    { "vcfEnv",      "VCF ENV Select",    Kind::Choice, 0, 1, 0, 0, "ENV-1|ENV-2" },
    { "vcfLfoMod",   "VCF LFO Mod",       Kind::Float,  0, 1, 0, 0, nullptr },
    { "keyFollow",   "VCF Key Follow",    Kind::Float,  0, 1.2f, 1.0f, 0, nullptr },

    { "vcaLevel",    "VCA Level",         Kind::Float,  0, 1, 0.8f, 0, nullptr },
    { "vcaLfoMod",   "VCA LFO Mod",       Kind::Choice, 0, 3, 0, 0, "0|1|2|3" },

    { "env1Attack",  "ENV-1 Attack",      Kind::Float,  0.001f, 5.0f, 0.005f, 0.3f, nullptr },
    { "env1Decay",   "ENV-1 Decay",       Kind::Float,  0.001f, 10.0f, 0.5f, 0.6f, nullptr },
    { "env1Sustain", "ENV-1 Sustain",     Kind::Float,  0, 1, 0.5f, 0, nullptr },
    { "env1Release", "ENV-1 Release",     Kind::Float,  0.001f, 10.0f, 0.4f, 0.6f, nullptr },
    { "env1KeyFol",  "ENV-1 Key Follow",  Kind::Bool,   0, 1, 0, 0, nullptr },
    { "env1Invert",  "ENV-1 Inverse",     Kind::Bool,   0, 1, 0, 0, nullptr },

    { "env2Attack",  "ENV-2 Attack",      Kind::Float,  0.001f, 5.0f, 0.005f, 0.3f, nullptr },
    { "env2Decay",   "ENV-2 Decay",       Kind::Float,  0.001f, 10.0f, 0.5f, 0.6f, nullptr },
    { "env2Sustain", "ENV-2 Sustain",     Kind::Float,  0, 1, 0.8f, 0, nullptr },
    { "env2Release", "ENV-2 Release",     Kind::Float,  0.001f, 10.0f, 0.4f, 0.6f, nullptr },
    { "env2KeyFol",  "ENV-2 Key Follow",  Kind::Bool,   0, 1, 0, 0, nullptr },
};

// Global (performance-level) parameters, ids without a part prefix.
namespace G
{
    enum Index
    {
        keyMode, splitPoint, drift, volume, hq,
        unisonVoices, unisonDetune, glide,
        velToVcf, velToVca, atToVcf, atToVca, atToVibrato,
        arpOn, arpHold, arpMode, arpRange, arpRate, arpClock, arpDivision,
        count
    };
}

inline constexpr ParamDesc kGlobalParams[G::count] =
{
    { "keyMode",      "Key Mode",          Kind::Choice, 0, 3, 0, 0, "Whole|Dual|Split|Unison" },
    { "splitPoint",   "Split Point",       Kind::Int,    24, 96, 60, 0, nullptr },
    { "drift",        "Analog Drift",      Kind::Float,  0, 20, 3, 0, nullptr },
    { "volume",       "Master Volume",     Kind::Float,  -60, 6, 0, 0, nullptr },
    { "hq",           "High Quality (2x)", Kind::Bool,   0, 1, 1, 0, nullptr },

    { "unisonVoices", "Unison Voices",     Kind::Int,    2, 16, 8, 0, nullptr },
    { "unisonDetune", "Unison Detune",     Kind::Float,  0, 50, 12, 0, nullptr },
    { "glide",        "Portamento",        Kind::Float,  0, 2, 0, 0.3f, nullptr },

    { "velToVcf",     "Velocity to VCF",   Kind::Float,  0, 1, 0, 0, nullptr },
    { "velToVca",     "Velocity to VCA",   Kind::Float,  0, 1, 0.4f, 0, nullptr },
    { "atToVcf",      "Aftertouch to VCF", Kind::Float,  0, 1, 0, 0, nullptr },
    { "atToVca",      "Aftertouch to VCA", Kind::Float,  0, 1, 0, 0, nullptr },
    { "atToVibrato",  "Aftertouch to Vibrato", Kind::Float, 0, 1, 0, 0, nullptr },

    { "arpOn",        "Arpeggio On",       Kind::Bool,   0, 1, 0, 0, nullptr },
    { "arpHold",      "Arpeggio Hold",     Kind::Bool,   0, 1, 0, 0, nullptr },
    { "arpMode",      "Arpeggio Mode",     Kind::Choice, 0, 3, 0, 0, "Up|Down|Up/Down|Random" },
    { "arpRange",     "Arpeggio Range",    Kind::Choice, 0, 3, 0, 0, "1|2|3|4" },
    { "arpRate",      "Arpeggio Rate",     Kind::Float,  1, 20, 6, 6, nullptr },
    { "arpClock",     "Arpeggio Clock",    Kind::Choice, 0, 2, 0, 0, "Internal|Host|MIDI" },
    { "arpDivision",  "Arpeggio Division", Kind::Choice, 0, 5, 3, 0, "1/4|1/8|1/8T|1/16|1/16T|1/32" },
};

// Beats per arpeggio step for each division choice.
inline constexpr double kArpDivisionBeats[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };

// Converts raw parameter values (in P order) into an engine Patch.
// Normalised (0..1) <-> real parameter values, identical to the plugin's JUCE ranges
// (NormalisableRange with setSkewForCentre; choices, switches and ints step evenly).
// The hardware bus carries normalised values, so the voice cards use these too.
inline float denormalise (const ParamDesc& d, float v01)
{
    v01 = v01 < 0.0f ? 0.0f : (v01 > 1.0f ? 1.0f : v01);
    if (d.kind == Kind::Bool)
        return v01 >= 0.5f ? 1.0f : 0.0f;                           // as juce::AudioParameterBool
    if (d.kind != Kind::Float)
        return d.min + std::nearbyint (v01 * (d.max - d.min));    // ties to even, like juce::roundToInt
    if (d.skewCentre > 0.0f)
    {
        const float skew = std::log (0.5f) / std::log ((d.skewCentre - d.min) / (d.max - d.min));
        if (v01 > 0.0f) v01 = std::exp (std::log (v01) / skew);
    }
    return d.min + (d.max - d.min) * v01;
}

inline float normalise (const ParamDesc& d, float value)
{
    float v = (value - d.min) / (d.max - d.min);
    v = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
    if (d.kind == Kind::Float && d.skewCentre > 0.0f && v > 0.0f)
    {
        const float skew = std::log (0.5f) / std::log ((d.skewCentre - d.min) / (d.max - d.min));
        v = std::exp (std::log (v) * skew);
    }
    return v;
}

inline Patch patchFromValues (const float* v)
{
    auto i = [v] (int idx) { return (int) (v[idx] + 0.5f); };
    auto b = [v] (int idx) { return v[idx] > 0.5f; };

    Patch p;
    p.lfoWave   = (LfoWave) i (P::lfoWave);
    p.lfoRate   = v[P::lfoRate];
    p.lfoDelay  = v[P::lfoDelay];
    p.vcoLfoMod = v[P::vcoLfoMod];
    p.vcoEnvMod = v[P::vcoEnvMod];
    p.modTarget = (ModTarget) i (P::modTarget);
    p.pwmAmount = v[P::pwmAmount];
    p.pwmSource = (PwmSource) i (P::pwmSource);
    p.vco1Wave  = (Vco1Wave) i (P::vco1Wave);
    p.vco1Range = i (P::vco1Range);
    p.crossMod  = v[P::crossMod];
    p.vco2Wave  = (Vco2Wave) i (P::vco2Wave);
    p.vco2Range = i (P::vco2Range);
    p.vco2Fine  = v[P::vco2Fine];
    p.vco2LowFreq = b (P::vco2LowFreq);
    p.sync      = b (P::sync);
    p.mix       = v[P::mix];
    p.hpfCutoff = v[P::hpfCutoff];
    p.vcfCutoff = v[P::vcfCutoff];
    p.resonance = v[P::resonance];
    p.slope24   = b (P::slope24);
    p.vcfEnvMod = v[P::vcfEnvMod];
    p.vcfEnv    = (EnvSelect) i (P::vcfEnv);
    p.vcfLfoMod = v[P::vcfLfoMod];
    p.keyFollow = v[P::keyFollow];
    p.vcaLevel  = v[P::vcaLevel];
    p.vcaLfoMod = i (P::vcaLfoMod);
    p.env1 = { v[P::env1Attack], v[P::env1Decay], v[P::env1Sustain], v[P::env1Release], b (P::env1KeyFollow) };
    p.env1Invert = b (P::env1Invert);
    p.env2 = { v[P::env2Attack], v[P::env2Decay], v[P::env2Sustain], v[P::env2Release], b (P::env2KeyFollow) };
    return p;
}

} // namespace saturn
