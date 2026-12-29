// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 firmware - from control values to DAC codes.
//
// The voice card computes every control voltage in musical units first (notes, octaves,
// gains) and only then turns it into a 16-bit DAC code. The scalings below are the
// contract with the analog circuit; the phase 2 schematics have to provide them (and the
// trimmers / autotune absorb part tolerances):
//
//   Pitch (VCO-1, VCO-2)   linear in octaves: code 0 = MIDI note -24 (2.04 Hz),
//                          full scale = 14 octaves higher (note 144). Autotune corrects the
//                          real VCO response through a per-oscillator table.
//   Pulse width            duty cycle 0..100 % over the full DAC range.
//   VCAs (AS2164)          the AS2164 is exponential: -33 mV per dB. Code 0 = unity gain,
//                          full scale = 100 dB attenuation (fully off): 0-5 V through 1k / 2.49k
//                          (with the VC pin's own 10k) gives 0-3.33 V. Used for VCO levels,
//                          cross mod depth, resonance and the two output VCAs.
//   HPF / VCF cutoff       linear in octaves above 20 Hz, 0..11 octaves over the full range
//                          (0.4545 V per octave); op-amp summers on the card turn this into
//                          the AS2164 HPF control (-0.437 V/V) and the AS3109 VC pin (-19 mV/oct).
//
// The values and their SPICE checks: hardware/voice-card/DESIGN.md.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace saturn::fw
{

constexpr float kPitchNoteAtZero = -24.0f;
constexpr float kPitchSpanSemitones = 168.0f;   // 14 octaves
constexpr float kCodesPerSemitone = 65535.0f / kPitchSpanSemitones;
constexpr float kVcaRangeDb = 100.0f;
constexpr float kFilterSpanOctaves = 11.0f;
// Cross mod: VCO-2's triangle/sine reaches VCO-1's exponential input through an AS2164
// channel. At unity gain it swings VCO-1 by +-3 octaves (set by the summing resistor).
constexpr float kXmodOctavesAtUnity = 3.0f;

inline uint16_t toCode (float unit)
{
    return (uint16_t) std::lround (std::clamp (unit, 0.0f, 1.0f) * 65535.0f);
}

inline uint16_t nominalPitchCode (float note)
{
    return toCode ((note - kPitchNoteAtZero) / kPitchSpanSemitones);
}

inline uint16_t vcaCode (float gain)
{
    if (gain <= 1.0e-5f) return 65535;                     // off
    const float attenuationDb = -20.0f * std::log10 (std::min (gain, 1.0f));
    return toCode (attenuationDb / kVcaRangeDb);
}

inline uint16_t filterCode (float octavesAbove20Hz)
{
    return toCode (octavesAbove20Hz / kFilterSpanOctaves);
}

inline uint16_t dutyCode (float duty) { return toCode (duty); }

//==============================================================================
// Per-oscillator pitch calibration, written by autotune: the DAC code that plays each
// reference note exactly. Between points the code is interpolated linearly (the VCOs are
// exponential, so code vs note is nearly a straight line); outside, the end segments extend.
struct PitchTable
{
    static constexpr int kPoints = 11;
    static constexpr float firstNote = 12.0f;    // C0
    static constexpr float noteStep = 12.0f;     // one point per octave, C0 .. C10 (16.7 kHz)

    float code[kPoints];

    static float noteAt (int i) { return firstNote + noteStep * (float) i; }

    void setNominal()
    {
        for (int i = 0; i < kPoints; ++i)
            code[i] = (noteAt (i) - kPitchNoteAtZero) * kCodesPerSemitone;
    }

    // Cubic (Catmull-Rom) through the tuned points, so the gentle curve of a real exponential
    // converter (high-frequency droop) is followed between them; straight lines beyond the ends.
    uint16_t codeFor (float note) const
    {
        const float pos = (note - firstNote) / noteStep;
        float c;
        if (pos <= 0.0f)
            c = code[0] + (code[1] - code[0]) * pos;
        else if (pos >= (float) (kPoints - 1))
            c = code[kPoints - 1] + (code[kPoints - 1] - code[kPoints - 2]) * (pos - (float) (kPoints - 1));
        else
        {
            const int i = std::min ((int) pos, kPoints - 2);
            const float t = pos - (float) i;
            const float p0 = i > 0 ? code[i - 1] : 2.0f * code[i] - code[i + 1];
            const float p1 = code[i], p2 = code[i + 1];
            const float p3 = i + 2 < kPoints ? code[i + 2] : 2.0f * code[i + 1] - code[i];
            c = p1 + 0.5f * t * (p2 - p0 + t * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + t * (3.0f * (p1 - p2) + p3 - p0)));
        }
        return (uint16_t) std::lround (std::clamp (c, 0.0f, 65535.0f));
    }

    // Codes per semitone around a note (used by autotune to step towards the target).
    float slopeAt (float note) const
    {
        const int i = std::clamp ((int) std::floor ((note - firstNote) / noteStep), 0, kPoints - 2);
        return (code[i + 1] - code[i]) / noteStep;
    }
};

// What is stored in flash on each card.
struct Calibration
{
    static constexpr uint32_t kMagic = 0x53313643; // "S16C"
    static constexpr uint32_t kVersion = 1;

    uint32_t magic = kMagic;
    uint32_t version = kVersion;
    PitchTable pitch[4];          // voice 0 VCO-1, VCO-2, voice 1 VCO-1, VCO-2
    uint32_t checksum = 0;

    void setNominal()
    {
        magic = kMagic;
        version = kVersion;
        for (auto& t : pitch) t.setNominal();
        checksum = computeChecksum();
    }

    uint32_t computeChecksum() const
    {
        // FNV-1a over everything before the checksum
        const auto* b = reinterpret_cast<const uint8_t*> (this);
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < offsetof (Calibration, checksum); ++i)
            h = (h ^ b[i]) * 16777619u;
        return h;
    }

    bool valid() const { return magic == kMagic && version == kVersion && checksum == computeChecksum(); }
};

} // namespace saturn::fw
