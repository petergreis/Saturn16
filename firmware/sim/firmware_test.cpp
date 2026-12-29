// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 firmware - full-system simulation and tests.
//
// Runs the master controller and all 8 voice cards on the computer: bus frames go from the
// master to every card, replies come back on a shared line, and each card's 4 oscillators
// are simulated VCOs with realistic errors (scale, offset, high-frequency droop) so autotune
// can be tested end to end.
#include "../core/MasterController.h"
#include "../core/VoiceCard.h"
#include "../../Source/engine/VoiceMath.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace saturn;
using namespace saturn::fw;

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { std::printf ("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

//==============================================================================
// An AS3340-like VCO with an imperfect exponential converter.
struct SimVco
{
    float scale = 1.0f;        // octaves per nominal octave (resistor tolerance, tempco)
    float offsetOct = 0.0f;    // offset in octaves
    float droopHz = 60000.0f;  // high-frequency droop (bulk emitter resistance)
    bool dead = false;

    float hzForCode (uint16_t code) const
    {
        if (dead) return 0.0f;
        const float octaves = (float) code / 65535.0f * kPitchSpanSemitones / 12.0f;
        const float ideal = noteToHz (kPitchNoteAtZero) * std::exp2 (octaves * scale + offsetOct);
        return ideal / (1.0f + ideal / droopHz);
    }
};

std::vector<uint8_t> replyLine;   // shared open-drain UART from all cards to the master

struct SimCardHal : CardHal
{
    int idPins = 0;
    uint16_t dac[3][8] {};
    uint8_t switches[2] {};
    SimVco vco[4];
    std::vector<uint8_t> flash;
    double now = 0.0;
    struct Pending { bool armed = false; double readyAt = 0.0; } measure[4];
    std::mt19937 noise { 1234 };

    int cardId() override { return idPins; }
    void writeDac (int chip, int ch, uint16_t code) override { dac[chip][ch] = code; }
    void setSwitches (int v, uint8_t bits) override { switches[v] = bits; }

    uint16_t pitchCode (int osc) const { return dac[osc / 2][osc % 2]; }

    void startMeasure (int osc, int periods) override
    {
        const float hz = vco[osc].hzForCode (pitchCode (osc));
        measure[osc].armed = true;
        measure[osc].readyAt = now + (hz > 0.0f ? periods / hz : 1.0e9);
    }
    bool readMeasure (int osc, float& hz) override
    {
        if (! measure[osc].armed || now < measure[osc].readyAt) return false;
        measure[osc].armed = false;
        std::normal_distribution<float> jitter (0.0f, 0.02f);   // 0.02 cent of timing noise
        hz = vco[osc].hzForCode (pitchCode (osc)) * std::exp2 (jitter (noise) / 1200.0f);
        return true;
    }
    void sendReply (const uint8_t* b, int n) override { replyLine.insert (replyLine.end(), b, b + n); }
    bool loadCalibration (void* data, size_t size) override
    {
        if (flash.size() != size) return false;
        std::memcpy (data, flash.data(), size);
        return true;
    }
    void saveCalibration (const void* data, size_t size) override
    {
        flash.assign ((const uint8_t*) data, (const uint8_t*) data + size);
    }
};

struct SimMasterHal : MasterHal
{
    std::vector<VoiceCard*> cards;
    std::map<std::string, std::vector<uint8_t>> files;
    std::vector<int> corruptNext;   // byte indices to corrupt in the next frame
    long framesSent = 0, bytesSent = 0;

    void busWrite (const uint8_t* frame, int n) override
    {
        std::vector<uint8_t> f (frame, frame + n);
        for (int i : corruptNext) if (i < n) f[(size_t) i] ^= 0x5A;
        corruptNext.clear();
        ++framesSent;
        bytesSent += n;
        for (auto* c : cards) c->receive (f.data(), n);   // every card sees every frame
    }
    int replyRead (uint8_t* buffer, int maxLength) override
    {
        const int n = std::min (maxLength, (int) replyLine.size());
        std::copy (replyLine.begin(), replyLine.begin() + n, buffer);
        replyLine.erase (replyLine.begin(), replyLine.begin() + n);
        return n;
    }
    bool readFile (const char* name, uint8_t* data, size_t size, size_t& read) override
    {
        auto it = files.find (name);
        if (it == files.end()) return false;
        read = std::min (size, it->second.size());
        std::memcpy (data, it->second.data(), read);
        return true;
    }
    bool writeFile (const char* name, const uint8_t* data, size_t size) override
    {
        files[name].assign (data, data + size);
        return true;
    }
};

//==============================================================================
struct Rig
{
    SimMasterHal masterHal;
    SimCardHal cardHal[8];
    std::vector<std::unique_ptr<VoiceCard>> cards;
    MasterController master { masterHal };
    double now = 0.0;

    Rig()
    {
        std::mt19937 rng (42);
        std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        for (int i = 0; i < 8; ++i)
        {
            cardHal[i].idPins = i;
            for (auto& v : cardHal[i].vco)
            {
                v.scale = 1.0f + 0.03f * u (rng);           // +-3 % scale error
                v.offsetOct = 0.08f * u (rng);              // +-1 semitone offset
                v.droopHz = 100000.0f + 40000.0f * u (rng);  // about 7-14 % flat at 10 kHz, uncompensated
            }
            cards.push_back (std::make_unique<VoiceCard> (cardHal[i]));
            cards.back()->begin();
            masterHal.cards.push_back (cards.back().get());
        }
        master.begin();
    }

    // Runs for ms milliseconds: master at 1 kHz, cards at 10 kHz.
    void run (int ms)
    {
        for (int t = 0; t < ms; ++t)
        {
            master.tick();
            for (int k = 0; k < 10; ++k)
            {
                now += 1.0e-4;
                for (int i = 0; i < 8; ++i) { cardHal[i].now = now; cards[(size_t) i]->tick (1.0e-4f); }
            }
        }
    }

    void midi (std::initializer_list<uint8_t> bytes)
    {
        std::vector<uint8_t> b (bytes);
        master.midiBytes (b.data(), b.size());
    }

    // Voices (card*2+voice) whose gate is on
    std::vector<int> gates() const
    {
        std::vector<int> g;
        for (int c = 0; c < 8; ++c)
            for (int v = 0; v < 2; ++v)
                if (cards[(size_t) c]->gate (v)) g.push_back (c * 2 + v);
        return g;
    }
    const VoiceCv& cv (int voice) const { return cards[(size_t) (voice / 2)]->cv (voice % 2); }

    // Pitch error (cents) of an oscillator for a note, through its calibration and its VCO.
    float pitchErrorCents (int card, int osc, float note) const
    {
        const uint16_t code = cards[(size_t) card]->calibration().pitch[osc].codeFor (note);
        return 1200.0f * std::log2 (cardHal[card].vco[osc].hzForCode (code) / noteToHz (note));
    }
};

//==============================================================================
int main (int argc, char** argv)
{
    Rig rig;
    rig.run (200);

    // --- every card answers pings --------------------------------------------------------
    for (int c = 0; c < 8; ++c)
    {
        CHECK (rig.master.card (c).present);
        CHECK (rig.master.card (c).version == kFirmwareVersion);
    }

    // --- parameters: the cards end up with exactly the master's patch ----------------------
    {
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        for (int part = 0; part < 2; ++part)
            for (int i = 0; i < P::count; ++i)
                rig.master.setParam (part, i, u (rng));
        rig.run (2);
        int mismatches = 0;
        for (int part = 0; part < 2; ++part)
        {
            const Patch& m = rig.master.engine().getPatch (part);
            for (int c = 0; c < 8; ++c)
            {
                const Patch& p = rig.cards[(size_t) c]->patch (part);
                const float a[] = { m.lfoRate, m.lfoDelay, m.vcoLfoMod, m.vcoEnvMod, m.pwmAmount, m.crossMod, m.vco2Fine, m.mix,
                                    m.hpfCutoff, m.vcfCutoff, m.resonance, m.vcfEnvMod, m.vcfLfoMod, m.keyFollow, m.vcaLevel,
                                    m.env1.attack, m.env1.decay, m.env1.sustain, m.env1.release,
                                    m.env2.attack, m.env2.decay, m.env2.sustain, m.env2.release };
                const float b[] = { p.lfoRate, p.lfoDelay, p.vcoLfoMod, p.vcoEnvMod, p.pwmAmount, p.crossMod, p.vco2Fine, p.mix,
                                    p.hpfCutoff, p.vcfCutoff, p.resonance, p.vcfEnvMod, p.vcfLfoMod, p.keyFollow, p.vcaLevel,
                                    p.env1.attack, p.env1.decay, p.env1.sustain, p.env1.release,
                                    p.env2.attack, p.env2.decay, p.env2.sustain, p.env2.release };
                for (size_t k = 0; k < std::size (a); ++k)
                    if (std::fabs (a[k] - b[k]) > 1.0e-3f * std::max (1.0f, std::fabs (a[k]))) ++mismatches;
                if ((int) m.vco1Wave != (int) p.vco1Wave || (int) m.vco2Wave != (int) p.vco2Wave || m.vco1Range != p.vco1Range
                    || m.sync != p.sync || m.slope24 != p.slope24 || (int) m.vcfEnv != (int) p.vcfEnv || m.env1Invert != p.env1Invert)
                    ++mismatches;
            }
        }
        CHECK (mismatches == 0);
        if (mismatches) std::printf ("  %d parameter mismatches\n", mismatches);
    }

    // A known, plain patch for the note tests: load the Init patch into both parts
    rig.master.loadPatch (0, 1);
    rig.master.loadPatch (1, 1);
    rig.master.setParam (0, P::env2Release, normalise (kPartParams[P::env2Release], 0.05f));
    rig.master.setParam (1, P::env2Release, normalise (kPartParams[P::env2Release], 0.05f));
    rig.run (5);

    // --- notes: rotating voice assignment, pitch, envelope ---------------------------------
    {
        rig.midi ({ 0x90, 60, 100 });
        rig.run (60);
        auto g = rig.gates();
        CHECK (g.size() == 1);
        if (g.size() == 1)
        {
            const auto& c = rig.cv (g[0]);
            CHECK (std::fabs (c.pitch[0] - 60.0f) < 0.01f);      // 8', no modulation
            CHECK (c.vcaL > 0.05f && c.vcaR > 0.05f);
        }
        rig.midi ({ 0x90, 64, 100, 67, 100, 72, 100 });           // running status
        rig.run (10);
        g = rig.gates();
        CHECK (g.size() == 4);
        rig.midi ({ 0x80, 60, 0, 64, 0, 67, 0, 72, 0 });
        rig.run (600);
        CHECK (rig.gates().empty());
        float loudest = 0.0f;
        for (int v = 0; v < 16; ++v) loudest = std::max (loudest, rig.cv (v).vcaL);
        CHECK (loudest < 0.01f);                                  // released and decayed
    }

    // --- master volume reaches the output VCAs (6 dB below unity at 0 dB) -----------------
    {
        rig.midi ({ 0x90, 60, 100 });
        rig.run (300);
        const auto g = rig.gates();
        const float at0 = g.empty() ? 0.0f : rig.cv (g[0]).vcaL;
        rig.master.setGlobal (G::volume, -6.0f);
        rig.run (2);
        const float atMinus6 = g.empty() ? 0.0f : rig.cv (g[0]).vcaL;
        CHECK (at0 > 0.05f && std::fabs (atMinus6 / at0 - 0.5012f) < 0.01f);
        rig.master.setGlobal (G::volume, 0.0f);
        rig.midi ({ 0x80, 60, 0 });
        rig.run (600);
    }

    // --- Dual: one note plays a voice on an Upper card (0-3) and one on a Lower card (4-7) -
    {
        rig.master.setGlobal (G::keyMode, 1.0f);
        rig.midi ({ 0x90, 48, 90 });
        rig.run (20);
        auto g = rig.gates();
        CHECK (g.size() == 2);
        if (g.size() == 2)
        {
            CHECK (g[0] < 8 && g[1] >= 8);
            CHECK ((rig.cv (g[0]).switches & 0x40) == 0);      // Upper voice -> Upper bus
            CHECK ((rig.cv (g[1]).switches & 0x40) != 0);      // Lower voice -> Lower bus
        }
        rig.midi ({ 0x80, 48, 0 });
        rig.master.setGlobal (G::keyMode, 0.0f);
        rig.run (600);
    }

    // --- LFO reaches the cards: vibrato via VCO LFO MOD ------------------------------------
    {
        rig.master.setParam (0, P::lfoRate, normalise (kPartParams[P::lfoRate], 5.0f));
        rig.master.setParam (0, P::vcoLfoMod, normalise (kPartParams[P::vcoLfoMod], 0.1f));    // +-1.2 semitones
        rig.midi ({ 0x90, 60, 100 });
        float lo = 1e9f, hi = -1e9f;
        for (int t = 0; t < 400; ++t)
        {
            rig.run (1);
            for (int v : rig.gates()) { lo = std::min (lo, rig.cv (v).pitch[0]); hi = std::max (hi, rig.cv (v).pitch[0]); }
        }
        std::printf ("vibrato: pitch swings %.2f semitones (VCO LFO MOD 0.1 = +-1.2)\n", hi - lo);
        CHECK (hi - lo > 2.0f && hi - lo < 2.6f);
        rig.midi ({ 0x80, 60, 0 });
        rig.master.setParam (0, P::vcoLfoMod, 0.0f);
        rig.run (600);
    }

    // --- autotune: every oscillator within 0.2 cent at the reference notes ------------------
    {
        rig.cardHal[5].vco[3].dead = true;    // one broken oscillator
        float before = 0.0f;
        for (int c = 0; c < 8; ++c)
            for (int o = 0; o < 4; ++o)
                if (! rig.cardHal[c].vco[o].dead)
                    before = std::max (before, std::fabs (rig.pitchErrorCents (c, o, 60.0f)));

        rig.master.startTune();
        int ms = 0;
        auto allReported = [&rig] { for (int c = 0; c < 8; ++c) if (! rig.master.card (c).tuneReported) return false; return true; };
        while (! allReported() && ms < 20000) { rig.run (10); ms += 10; }
        CHECK (allReported());
        std::printf ("autotune: all cards reported after %.1f s (simulated)\n", ms / 1000.0);

        float worstReported = 0.0f, worstToC8 = 0.0f, worstToC9 = 0.0f;
        for (int c = 0; c < 8; ++c)
            for (int o = 0; o < 4; ++o)
            {
                const bool broken = (c == 5 && o == 3);
                const auto status = rig.master.card (c).tune[o];
                CHECK (status == (broken ? bus::TuneStatus::NoSignal : bus::TuneStatus::Ok));
                if (broken) continue;
                worstReported = std::max (worstReported, rig.master.card (c).tuneErrorCents[o]);
                for (float note = 12.0f; note <= 120.0f; note += 0.5f)
                {
                    const float e = std::fabs (rig.pitchErrorCents (c, o, note));
                    worstToC9 = std::max (worstToC9, e);
                    if (note <= 108.0f) worstToC8 = std::max (worstToC8, e);
                }
            }
        std::printf ("autotune: error before %.1f cents at C4; after: %.2f cents at the reference notes, "
                     "%.2f cents worst over C0-C8, %.2f over C0-C9\n", before, worstReported, worstToC8, worstToC9);
        CHECK (before > 20.0f);
        CHECK (worstReported <= 0.2f);
        CHECK (worstToC8 < 1.5f);
        CHECK (worstToC9 < 5.0f);
        CHECK (! rig.cardHal[0].flash.empty());               // calibration stored

        // A card restarted later loads its stored calibration
        VoiceCard again (rig.cardHal[2]);
        again.begin();
        CHECK (std::memcmp (&again.calibration(), &rig.cards[2]->calibration(), sizeof (Calibration)) == 0);
    }

    // --- bus errors: corrupted frames are dropped, the next ones still arrive ---------------
    {
        const int errorsBefore = rig.cards[0]->crcErrors();
        rig.masterHal.corruptNext = { 6 };
        rig.master.setParam (0, P::vcfCutoff, 0.25f);         // lost
        rig.master.setParam (0, P::resonance, 0.5f);          // arrives
        rig.run (2);
        CHECK (rig.cards[0]->crcErrors() == errorsBefore + 1);
        CHECK (std::fabs (rig.cards[0]->patch (0).resonance - 0.5f) < 0.001f);
        rig.master.sendFullState();                           // recovers the lost value
        rig.run (2);
        CHECK (std::fabs (rig.cards[0]->patch (0).vcfCutoff - 0.25f) < 0.001f);
        rig.run (100);
        CHECK ((rig.master.card (0).status & bus::kStatusCrcErrors) != 0 || rig.master.card (0).present);
    }

    // --- patch bank: Encore JP-8 dump over MIDI, program change, save and reload ----------
    if (argc > 1)
    {
        std::ifstream f (argv[1], std::ios::binary);
        std::vector<uint8_t> syx ((std::istreambuf_iterator<char> (f)), {});
        CHECK (syx.size() == 128 * 64);
        rig.master.midiBytes (syx.data(), syx.size());
        CHECK (std::string (rig.master.bank().slot (0).name) == "JP-8 A11");
        CHECK (std::string (rig.master.bank().slot (127).name) == "JP-8 B88");
        rig.midi ({ 0xC0, 0 });
        rig.run (2);
        CHECK (std::fabs (rig.cards[3]->patch (0).vcfCutoff - 90.0f / 255.0f) < 0.001f);
        CHECK ((int) rig.cards[3]->patch (0).vco1Wave == (int) Vco1Wave::Pulse);

        SimMasterHal fresh;
        fresh.files = rig.masterHal.files;
        PatchStore reloaded;
        CHECK (reloaded.load (fresh));
        CHECK (std::string (reloaded.slot (5).name) == "JP-8 A16");
        CHECK (std::memcmp (reloaded.slot (77).values, rig.master.bank().slot (77).values, sizeof (StoredPatch::values)) == 0);
        fresh.files["PATCHES.S16"][40] ^= 1;                  // damaged file is rejected
        PatchStore damaged;
        CHECK (! damaged.load (fresh));
    }
    else
    {
        std::printf ("(no .syx given: skipping the Encore import test)\n");
    }

    // --- bus load --------------------------------------------------------------------------
    {
        const long frames0 = rig.masterHal.framesSent, bytes0 = rig.masterHal.bytesSent;
        rig.master.setParam (0, P::lfoRate, normalise (kPartParams[P::lfoRate], 20.0f));
        rig.master.setParam (1, P::lfoRate, normalise (kPartParams[P::lfoRate], 20.0f));
        rig.run (1000);
        const double bitsPerSecond = (double) (rig.masterHal.bytesSent - bytes0) * 8.0;
        std::printf ("bus load, both LFOs running, idle keyboard: %ld frames/s, %.0f kbit/s (%.1f %% of 8 MHz SPI)\n",
                     rig.masterHal.framesSent - frames0, bitsPerSecond / 1000.0, bitsPerSecond / 8.0e6 * 100.0);
        CHECK (bitsPerSecond < 0.05 * 8.0e6);
    }

    if (failures == 0) std::printf ("firmware_test: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
