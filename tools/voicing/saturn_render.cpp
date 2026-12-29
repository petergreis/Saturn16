// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Renders Saturn 16's engine with the same test settings as the Jup-8 V measurement jobs,
// so tools/voicing/compare.py can analyse both the same way.
// Usage: saturn_render <output folder>
#include "engine/Synth.h"
#include <cstdio>
#include <string>
#include <vector>
#include <cmath>

using namespace saturn;

static void writeWav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) { std::perror (path.c_str()); return; }
    const uint32_t n = (uint32_t) l.size(), bytes = n * 2 * 4;
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVE", 1, 4, f);
    std::fwrite ("fmt ", 1, 4, f); u32 (16); u16 (3); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 8); u16 (8); u16 (32);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (uint32_t i = 0; i < n; ++i) { std::fwrite (&l[i], 4, 1, f); std::fwrite (&r[i], 4, 1, f); }
    std::fclose (f);
}

static Patch neutral()
{
    Patch p;
    p.vcoLfoMod = p.vcoEnvMod = p.pwmAmount = p.crossMod = 0.0f;
    p.vcfEnvMod = p.vcfLfoMod = 0.0f;
    p.keyFollow = 0.0f;
    p.hpfCutoff = 0.0f;
    p.resonance = 0.0f;
    p.vcaLevel = 1.0f;
    p.env1 = { 0.001f, 1.0f, 1.0f, 0.12f, false };
    p.env2 = { 0.001f, 1.0f, 1.0f, 0.12f, false };
    return p;
}

static void render (const std::string& path, const Patch& p, int note, double start, double dur, double total)
{
    const int sr = 48000;
    Synth s;
    s.prepare ((float) sr);
    s.setDrift (0.0f);
    s.setExpression ({ 0, 0, 0, 0, 0 });
    s.setPatch (0, p);
    std::vector<float> L ((size_t) (total * sr)), R (L.size());
    const int on = (int) (start * sr), off = (int) ((start + dur) * sr);
    int pos = 0;
    auto run = [&] (int to) { if (to > pos) { s.render (L.data() + pos, R.data() + pos, to - pos); pos = to; } };
    run (on);  s.noteOn (note, 0.8f);
    run (off); s.noteOff (note);
    run ((int) L.size());
    writeWav (path, L, R, sr);
}

int main (int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : ".";

    // 10: filter with noise
    for (int s24 = 1; s24 >= 0; --s24)
        for (int r : { 0, 50, 85 })
            for (int c : { 10, 25, 40, 55, 70, 85 })
            {
                Patch p = neutral();
                p.vco2Wave = Vco2Wave::Noise; p.mix = 1.0f;
                p.vcfCutoff = (float) c / 100.0f; p.resonance = (float) r / 100.0f; p.slope24 = s24 == 1;
                char name[128];
                std::snprintf (name, sizeof name, "%s/vcf-%s-r%03d-c%03d.wav", out.c_str(), s24 ? "24db" : "12db", r, c);
                render (name, p, 60, 0.05, 3.0, 3.2);
            }

    // 11: self-oscillation
    for (int s24 = 1; s24 >= 0; --s24)
        for (int c : { 20, 30, 40, 50, 60, 70, 80 })
        {
            Patch p = neutral();
            p.vco2Wave = Vco2Wave::Noise; p.mix = 1.0f;
            p.vcfCutoff = (float) c / 100.0f; p.resonance = 1.0f; p.slope24 = s24 == 1;
            char name[128];
            std::snprintf (name, sizeof name, "%s/selfosc-%s-c%03d.wav", out.c_str(), s24 ? "24db" : "12db", c);
            render (name, p, 60, 0.05, 2.0, 2.2);
        }

    // 13: envelopes on the VCA; times are the Jup-8 V display values of the jobs
    const float attack[]  = { 0.0414f, 0.143f, 0.366f, 0.773f };
    const char* aName[]   = { "025", "035", "045", "055" };
    const float decay[]   = { 0.0148f, 0.121f, 0.511f, 1.502f };
    const char* dName[]   = { "015", "025", "035", "045" };
    for (int i = 0; i < 4; ++i)
    {
        Patch p = neutral(); p.vco1Wave = Vco1Wave::Saw; p.mix = 0.0f; p.vcfCutoff = 1.0f;
        p.env2 = { attack[i], 1.0f, 1.0f, 0.12f, false };
        render (out + "/env-attack-" + aName[i] + ".wav", p, 48, 0.1, 6.0, 6.5);

        p.env2 = { 0.0005f, decay[i], 0.0f, 0.12f, false };
        render (out + "/env-decay-" + dName[i] + ".wav", p, 48, 0.1, 6.0, 6.5);

        p.env2 = { 0.0005f, 1.0f, 1.0f, decay[i], false };
        render (out + "/env-release-" + dName[i] + ".wav", p, 48, 0.1, 1.0, 6.5);
    }

    // 14: oscillators
    for (auto [w, n] : { std::pair<Vco1Wave, const char*> { Vco1Wave::Saw, "vco1-saw" }, { Vco1Wave::Square, "vco1-square" },
                         { Vco1Wave::Triangle, "vco1-triangle" } })
    {
        Patch p = neutral(); p.vco1Wave = w; p.mix = 0.0f; p.vcfCutoff = 1.0f;
        render (out + "/" + n + ".wav", p, 48, 0.05, 1.5, 1.7);
    }
    {
        Patch p = neutral(); p.vco2Wave = Vco2Wave::Sine; p.mix = 1.0f; p.vcfCutoff = 1.0f;
        render (out + "/vco2-sine.wav", p, 48, 0.05, 1.5, 1.7);
    }
    // 15: resonance law and cross mod with VCO-2 in low frequency mode
    for (int c : { 40, 60 })
        for (int r : { 0, 20, 35, 50, 65, 75, 85, 92, 97 })
        {
            Patch p = neutral();
            p.vco2Wave = Vco2Wave::Noise; p.mix = 1.0f;
            p.vcfCutoff = (float) c / 100.0f; p.resonance = (float) r / 100.0f; p.slope24 = true;
            char name[128];
            std::snprintf (name, sizeof name, "%s/res-c%03d-r%03d.wav", out.c_str(), c, r);
            render (name, p, 60, 0.05, 3.0, 3.2);
        }
    {
        Patch p = neutral(); p.vco2Wave = Vco2Wave::Sine; p.vco2LowFreq = true; p.mix = 1.0f; p.vcfCutoff = 1.0f;
        render (out + "/lowvco2-sine.wav", p, 60, 0.05, 4.0, 4.2);
    }
    for (int note : { 36, 60 })
        for (int x : { 10, 25, 50, 75, 100 })
        {
            Patch p = neutral(); p.vco1Wave = Vco1Wave::Saw; p.vco2Wave = Vco2Wave::Sine; p.vco2LowFreq = true;
            p.mix = 0.0f; p.vcfCutoff = 1.0f; p.crossMod = (float) x / 100.0f;
            char name[128];
            std::snprintf (name, sizeof name, "%s/xmodlow-n%d-x%03d.wav", out.c_str(), note, x);
            render (name, p, note, 0.05, 4.0, 4.2);
        }
    std::printf ("rendered to %s\n", out.c_str());
    return 0;
}
