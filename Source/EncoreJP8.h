// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - importer for Roland Jupiter-8 patches dumped by the Encore Electronics JP8MK
// MIDI retrofit (no JUCE dependency).
//
// Format (Encore JP8MK manual, https://encoreelectronics.com/jp8mk.pdf):
//   F0 00 00 2F 03 00 <patch number 00-7F> <56 data bytes> F7
//   The 28 patch bytes are each sent as two nibbles, high nibble first.
//   00 protect, 01 VCO-2 range, 02 VCO LFO mod, 03 VCO ENV mod, 04 PWM, 05 cross mod,
//   06 VCO-2 fine tune, 07 source mix, 08 VCF cutoff, 09 resonance, 0A VCF ENV mod,
//   0B ENV-1 sustain, 0C ENV-2 sustain, 0D LFO rate, 0E LFO delay, 0F HPF, 10 VCF LFO mod,
//   11 VCF key follow, 12 VCA level, 13-15 ENV-1 A/D/R, 16-18 ENV-2 A/D/R,
//   19 bits 7-6 LFO wave, 5-4 VCO mod target, 3-2 PWM source, 1-0 VCO-1 range
//   1A bits 5-4 VCO-1 wave, 3-2 VCO-2 wave, 1-0 VCA LFO mod
//   1B bit 1 sync (0 = on), 2 VCO-2 low freq (0 = low), 3 slope (0 = 24 dB),
//      4 VCF env (1 = ENV-1), 5 ENV-1 key follow (0 = on), 6 ENV-1 polarity (0 = inverted),
//      7 ENV-2 key follow (0 = on)
//
// Slider values are mapped to Saturn 16's parameter units. Time and rate curves follow the
// Jupiter-8 specification ranges (attack 1 ms-5 s, decay/release 1 ms-10 s, LFO 0.05-40 Hz,
// delay 0-4 s); the exact curve of the hardware's sliders is approximated.
#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include <algorithm>

namespace saturn::encore
{

struct ImportedPatch
{
    int number = 0;                                      // 0-127 (65-128 = Encore extra bank)
    std::vector<std::pair<std::string, float>> values;   // Saturn 16 parameter id suffix -> value
    uint8_t raw[28] {};
};

inline float unit (int v)                     { return std::clamp ((float) v / 255.0f, 0.0f, 1.0f); }
inline float unitFrom (int v, int lo, int hi) { return std::clamp ((float) (v - lo) / (float) (hi - lo), 0.0f, 1.0f); }

inline ImportedPatch decodePatch (const uint8_t* b, int number)
{
    ImportedPatch p;
    p.number = number;
    std::copy (b, b + 28, p.raw);
    auto& v = p.values;

    // Sliders
    // VCO-2 range is a 4-position switch stored as 00 / 55 / AA / FF (16' / 8' / 4' / 2')
    v.push_back ({ "vco2Range",   (float) std::min (3, (b[0x01] + 42) / 85) });
    v.push_back ({ "vcoLfoMod",   unitFrom (b[0x02], 0x0D, 0xFF) });
    v.push_back ({ "vcoEnvMod",   unitFrom (b[0x03], 0x0E, 0xFF) });
    v.push_back ({ "pwmAmount",   unit (b[0x04]) });
    v.push_back ({ "crossMod",    unit (b[0x05]) });
    v.push_back ({ "vco2Fine",    std::clamp (((float) b[0x06] - 127.5f) / 122.5f * 50.0f, -50.0f, 50.0f) });
    v.push_back ({ "mix",         unit (b[0x07]) });
    v.push_back ({ "vcfCutoff",   unit (b[0x08]) });
    v.push_back ({ "resonance",   unit (b[0x09]) });
    v.push_back ({ "vcfEnvMod",   unit (b[0x0A]) });
    v.push_back ({ "env1Sustain", unit (b[0x0B]) });
    v.push_back ({ "env2Sustain", unit (b[0x0C]) });
    v.push_back ({ "lfoRate",     0.05f * std::pow (800.0f, unit (b[0x0D])) });            // 0.05-40 Hz
    v.push_back ({ "lfoDelay",    4.0f * std::pow (unit (b[0x0E]), 1.6f) });                // 0-4 s
    v.push_back ({ "hpfCutoff",   unit (b[0x0F]) });
    v.push_back ({ "vcfLfoMod",   unit (b[0x10]) });
    v.push_back ({ "keyFollow",   1.2f * unit (b[0x11]) });                                 // 0-120 %
    v.push_back ({ "vcaLevel",    unit (b[0x12]) });

    auto attack = [] (int x) { return 0.001f + 5.0f  * std::pow (unit (x), 3.7f); };
    auto timeDR = [] (int x) { return 0.001f + 10.0f * std::pow (unit (x), 4.3f); };
    v.push_back ({ "env1Attack",  attack (b[0x13]) });
    v.push_back ({ "env1Decay",   timeDR (b[0x14]) });
    v.push_back ({ "env1Release", timeDR (b[0x15]) });
    v.push_back ({ "env2Attack",  attack (b[0x16]) });
    v.push_back ({ "env2Decay",   timeDR (b[0x17]) });
    v.push_back ({ "env2Release", timeDR (b[0x18]) });

    // Switches (Saturn 16 choice indices)
    const int s19 = b[0x19], s1A = b[0x1A], s1B = b[0x1B];
    const int lfoWave[4]   = { 0, 1, 2, 3 };   // sine (=triangle-like), ramp, square, random
    const int modTarget[4] = { 1, 2, 0, 1 };   // n/a -> both, VCO-2, VCO-1, both
    const int pwmSource[4] = { 1, 2, 1, 0 };   // n/a -> manual, ENV-1, manual, LFO
    v.push_back ({ "lfoWave",    (float) lfoWave[(s19 >> 6) & 3] });
    v.push_back ({ "modTarget",  (float) modTarget[(s19 >> 4) & 3] });
    v.push_back ({ "pwmSource",  (float) pwmSource[(s19 >> 2) & 3] });
    v.push_back ({ "vco1Range",  (float) (s19 & 3) });
    v.push_back ({ "vco1Wave",   (float) ((s1A >> 4) & 3) });
    v.push_back ({ "vco2Wave",   (float) ((s1A >> 2) & 3) });
    // The manual lists 00-11 = 0-3, but dumps show "11" on unmodulated patches: stored inverted.
    v.push_back ({ "vcaLfoMod",  (float) (3 - (s1A & 3)) });
    v.push_back ({ "sync",        ((s1B >> 1) & 1) == 0 ? 1.0f : 0.0f });
    v.push_back ({ "vco2LowFreq", ((s1B >> 2) & 1) == 0 ? 1.0f : 0.0f });
    v.push_back ({ "slope24",     ((s1B >> 3) & 1) == 0 ? 1.0f : 0.0f });
    v.push_back ({ "vcfEnv",      ((s1B >> 4) & 1) == 1 ? 0.0f : 1.0f });   // 0 = ENV-1 in Saturn 16
    v.push_back ({ "env1KeyFol",  ((s1B >> 5) & 1) == 0 ? 1.0f : 0.0f });
    v.push_back ({ "env1Invert",  ((s1B >> 6) & 1) == 0 ? 1.0f : 0.0f });
    v.push_back ({ "env2KeyFol",  ((s1B >> 7) & 1) == 0 ? 1.0f : 0.0f });
    return p;
}

// Parses every Encore JP8MK single-patch message in a .syx file's bytes.
inline std::vector<ImportedPatch> parseSysex (const uint8_t* data, size_t size)
{
    std::vector<ImportedPatch> patches;
    size_t i = 0;
    while (i < size)
    {
        if (data[i] != 0xF0) { ++i; continue; }
        size_t end = i + 1;
        while (end < size && data[end] != 0xF7) ++end;
        if (end >= size) break;

        const uint8_t* m = data + i;
        const size_t len = end - i + 1;
        // F0 00 00 2F 03 00 nn <56 nibbles> F7
        if (len == 64 && m[1] == 0x00 && m[2] == 0x00 && m[3] == 0x2F && m[4] == 0x03 && m[5] == 0x00)
        {
            uint8_t bytes[28];
            bool valid = true;
            for (int k = 0; k < 28; ++k)
            {
                const uint8_t hi = m[7 + 2 * k], lo = m[8 + 2 * k];
                valid = valid && hi < 16 && lo < 16;
                bytes[k] = (uint8_t) ((hi << 4) | lo);
            }
            if (valid)
                patches.push_back (decodePatch (bytes, m[6] & 0x7F));
        }
        i = end + 1;
    }
    return patches;
}

} // namespace saturn::encore
