// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - small helpers shared by the plugin voice and the voice-card firmware,
// so both turn a patch into pitch and envelope times the same way.
#pragma once

#include <cmath>

namespace saturn
{

inline float noteToHz (float note) { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }

// VCO range switch: 16' = -1 octave, 8' = 0, 4' = +1, 2' = +2
inline float rangeOctaves (int range) { return (float) (range - 1); }

// Envelope key follow: times halve every two octaves above middle C
inline float envTime (float seconds, bool keyFollow, int note)
{
    return keyFollow ? seconds * std::exp2 (-(float) (note - 60) / 24.0f) : seconds;
}

// VCO-2 LOW FREQ: off the keyboard, 7.7 Hz at 8' (Jup-8 V measurement). Offset in semitones
// from "note 60" pitch to the low-frequency pitch: 12 * log2 (7.7 / 261.626).
constexpr float kLowFreqOffsetSemitones = -61.0634f;

// Cross mod: VCO-1 exponential FM depth in octaves per unit of VCO-2 output, for VCO-2's sine
// (peak 0.84). Peak deviation is 30x - 0.9x^2 semitones (Jup-8 V: 2.9 st at 0.1, 28 at 1.0).
inline float crossModOctaves (float amount)
{
    return (30.0f * amount - 0.9f * amount * amount) / (12.0f * 0.84f);
}

} // namespace saturn
