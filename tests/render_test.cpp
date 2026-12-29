// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Renders a short demo with the Saturn 16 engine to a WAV file, without JUCE.
// Usage: render_test [output.wav]
// Checks that the engine produces finite, non-silent audio in all three key modes.
#include "engine/Synth.h"

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>

namespace
{
void writeWav (const char* path, const std::vector<float>& l, const std::vector<float>& r, int sampleRate)
{
    FILE* f = std::fopen (path, "wb");
    if (! f) return;
    const uint32_t frames = (uint32_t) l.size();
    const uint32_t dataBytes = frames * 2 * 2;
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + dataBytes); std::fwrite ("WAVE", 1, 4, f);
    std::fwrite ("fmt ", 1, 4, f); u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sampleRate);
    u32 ((uint32_t) sampleRate * 4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (dataBytes);
    for (uint32_t i = 0; i < frames; ++i)
    {
        for (float s : { l[i], r[i] })
        {
            const float c = s > 1.0f ? 1.0f : (s < -1.0f ? -1.0f : s);
            const int16_t v = (int16_t) std::lrint (c * 32767.0f);
            std::fwrite (&v, 2, 1, f);
        }
    }
    std::fclose (f);
}
}

int main (int argc, char** argv)
{
    const int sr = 48000;
    const int block = 256;
    saturn::Synth synth;
    synth.prepare ((float) sr);

    // Upper: brassy pad with PWM and a slow filter envelope.
    saturn::Patch upper;
    upper.vco1Wave = saturn::Vco1Wave::Saw;
    upper.vco2Wave = saturn::Vco2Wave::Pulse;
    upper.vco2Fine = 7.0f;
    upper.pwmSource = saturn::PwmSource::Lfo;
    upper.pwmAmount = 0.5f;
    upper.lfoRate = 0.8f;
    upper.vcfCutoff = 0.45f;
    upper.resonance = 0.35f;
    upper.vcfEnvMod = 0.4f;
    upper.env1 = { 0.4f, 1.5f, 0.4f, 1.0f, false };
    upper.env2 = { 0.2f, 1.0f, 0.8f, 1.2f, false };

    // Lower: cross-mod / sync lead to exercise those paths.
    saturn::Patch lower = upper;
    lower.sync = true;
    lower.crossMod = 0.4f;
    lower.vco2Range = 2;
    lower.vcoEnvMod = 0.15f;
    lower.modTarget = saturn::ModTarget::Vco2;
    lower.slope24 = false;

    synth.setPatch (0, upper);
    synth.setPatch (1, lower);

    std::vector<float> outL, outR;
    std::vector<float> l (block), r (block);
    bool ok = true;
    double peak = 0.0;

    auto run = [&] (double seconds)
    {
        const int blocks = (int) (seconds * sr / block);
        for (int b = 0; b < blocks; ++b)
        {
            synth.render (l.data(), r.data(), block);
            for (int i = 0; i < block; ++i)
            {
                if ((! std::isfinite (l[(size_t) i]) || ! std::isfinite (r[(size_t) i])) && ok)
                {
                    std::printf ("non-finite sample at %.3f s\n", (double) outL.size() / sr);
                    ok = false;
                }
                peak = std::fmax (peak, std::fabs (l[(size_t) i]));
                outL.push_back (l[(size_t) i]);
                outR.push_back (r[(size_t) i]);
            }
        }
    };

    const int chord[] = { 48, 55, 60, 64, 67, 71, 74, 76, 79 }; // 9 notes > 8 to test voice stealing in Dual

    for (int mode = 0; mode < 3; ++mode)
    {
        synth.setKeyMode ((saturn::KeyMode) mode);
        for (int n : chord) synth.noteOn (n, 0.8f);
        run (2.0);
        std::printf ("mode %d: %d voices active\n", mode, synth.activeVoiceCount());
        for (int n : chord) synth.noteOff (n);
        run (1.5);
    }

    // Unison with portamento
    synth.setKeyMode (saturn::KeyMode::Unison);
    synth.setUnison (8, 15.0f);
    synth.setGlide (0.15f);
    for (int n : { 48, 55, 60, 55 })
    {
        synth.noteOn (n, 0.9f);
        run (0.4);
        synth.noteOff (n);
    }
    run (1.0);
    std::printf ("unison: %d voices active after release tail\n", synth.activeVoiceCount());
    synth.setGlide (0.0f);

    // Arpeggiator: up/down over 2 octaves at 10 steps per second
    synth.setKeyMode (saturn::KeyMode::Whole);
    auto& arp = synth.getArpeggiator();
    arp.setMode (saturn::Arpeggiator::Mode::UpDown);
    arp.setRange (2);
    arp.setRateHz (10.0);
    synth.setArpeggiatorEnabled (true);
    for (int n : { 60, 64, 67 }) synth.noteOn (n, 0.8f);
    run (2.0);
    for (int n : { 60, 64, 67 }) synth.noteOff (n);
    run (0.5);
    synth.setArpeggiatorEnabled (false);
    run (5.0); // let release tails finish
    const int afterArp = synth.activeVoiceCount();
    std::printf ("arp: %d voices active after stop\n", afterArp);
    if (afterArp != 0) ok = false;

    writeWav (argc > 1 ? argv[1] : "saturn16_test.wav", outL, outR, sr);
    std::printf ("peak %.3f, %s\n", peak, ok ? "OK" : "FAILED");
    return (ok && peak > 0.01) ? 0 : 1;
}
