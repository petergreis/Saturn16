// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 firmware - one voice card: 2 voices, 24 control voltages, autotune.
//
// The card receives note events, parameter values and the LFO from the master (see
// docs/voice-bus-protocol.md), runs the 4 envelopes itself and writes every CV at the
// control rate (10 kHz on the RP2350). It uses the same patch math as the plugin
// (Source/Parameters.h, Source/engine/VoiceMath.h, Source/engine/Dsp.h), so a patch
// sounds the same on both, apart from what the analog circuit adds.
//
// DAC layout (three 8-channel DACs):
//   chip 0, ch 0-7: voice 0  Pitch1 Pitch2 Pw1 Pw2 Level1 Level2 XMod Hpf
//   chip 1, ch 0-7: voice 1  (same)
//   chip 2, ch 0-3: voice 0  Vcf Res VcaL VcaR
//   chip 2, ch 4-7: voice 1  (same)
//
// Switch bits per voice (setSwitches): bit 0-1 VCO-1 wave, bit 2-3 VCO-2 wave, bit 4 sync,
// bit 5 24 dB slope, bit 6 voice plays the Lower part (routes its outputs to the Lower bus).
// The board layer turns these into the switch drive it needs (see firmware/card_rp2350).
#pragma once

#include <array>
#include "Autotune.h"
#include "CvMap.h"
#include "Hal.h"
#include "../../Source/Parameters.h"
#include "../../Source/engine/Dsp.h"
#include "../../Source/protocol/VoiceBus.h"

namespace saturn::fw
{

constexpr uint8_t kFirmwareVersion = 1;

enum Cv : int { Pitch1, Pitch2, Pw1, Pw2, Level1, Level2, XMod, Hpf, Vcf, Res, VcaL, VcaR, kCvPerVoice };

// Control values of one voice in musical units, before the DAC mapping.
struct VoiceCv
{
    float pitch[2] {};      // MIDI note (fractional)
    float duty[2] {};       // pulse width, 0..1
    float level[2] {};      // mixer gains
    float xmod = 0.0f;      // cross mod VCA gain
    float hpfOct = -1.0f;   // octaves above 20 Hz (-1 = fully open, i.e. off)
    float vcfOct = 0.0f;
    float res = 0.0f;       // resonance VCA gain (1 = k of 4.5, beyond self-oscillation)
    float vcaL = 0.0f, vcaR = 0.0f;
    uint8_t switches = 0;
};

class VoiceCard
{
public:
    explicit VoiceCard (CardHal& h) : hal (h) {}

    // Reads the card id and the stored calibration, sets a default patch.
    void begin();

    // Feed received bus bytes (any chunking).
    void receive (const uint8_t* bytes, int length) { decoder.feed (bytes, length); }

    // Handles one decoded message addressed to this card or broadcast.
    void handle (const bus::Message& m);

    // One control tick: envelopes, CVs, DAC writes, autotune. dt in seconds.
    void tick (float dt);

    // Inspection (tests, diagnostics)
    int id() const                         { return cardId; }
    const VoiceCv& cv (int voice) const    { return cvs[(size_t) voice]; }
    const Patch& patch (int part) const    { return patches[(size_t) part]; }
    bool gate (int voice) const            { return voices[(size_t) voice].gate; }
    bool tuning() const                    { return tune.running(); }
    const Calibration& calibration() const { return cal; }
    int crcErrors() const                  { return decoder.crcErrors; }

private:
    struct VoiceState
    {
        bool gate = false;
        int note = 60, part = 0;
        float velocity = 1.0f, detune = 0.0f, pitchNote = 60.0f, lfoFade = 1.0f;
        Envelope env1, env2;
        float panL = 0.707f, panR = 0.707f;
    };

    void computeVoice (int v, float dt);
    void writeVoice (int v);
    void applyParam (int part, int index, uint16_t value);
    void finishTune();

    CardHal& hal;
    int cardId = 0;
    bus::Decoder decoder { [this] (const bus::Message& m) { if (m.card == cardId || m.card == bus::kBroadcast) handle (m); } };
    bus::Encoder replies { [this] (const uint8_t* b, int n) { hal.sendReply (b, n); } };

    std::array<std::array<float, P::count>, 2> norm {};
    std::array<Patch, 2> patches {};
    std::array<float, 2> lfo {};
    std::array<VoiceState, 2> voices {};
    std::array<VoiceCv, 2> cvs {};

    // Globals
    float bendSemitones = 0.0f, modWheel = 0.0f, pressure = 0.0f, glideSeconds = 0.0f, masterTune = 0.0f;
    // Master volume as output VCA gain. The VCAs can't go above unity, so they run 6 dB down and
    // the output board's converters add the 6 dB back: 0 dB volume = 0.5 here, +6 dB = 1.
    float volumeGain = 0.5f;
    Expression expression;

    Calibration cal;
    Autotune tune;
    int reportedCrcErrors = 0;
    bool resultsPending = false;
};

} // namespace saturn::fw
