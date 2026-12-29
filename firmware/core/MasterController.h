// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 firmware - the master board (Teensy 4.1).
//
// Runs the same engine as the plugin in control-only mode: MIDI in, key modes, voice
// assignment, unison, the arpeggiator and both LFOs. Voice events and parameter changes go
// out on the voice bus; the cards do the rest. A 1 ms tick drives everything:
//
//   every tick     engine control (arpeggiator, voice timing), LFO broadcast per part
//   every 10 ms    one card is pinged in turn (status, tune results)
//
// The front panel (phase 3) talks to it through setParam / setGlobal / loadPatch etc.
#pragma once

#include <array>
#include "Hal.h"
#include "MidiParser.h"
#include "PatchStore.h"
#include "../../Source/Parameters.h"
#include "../../Source/engine/Synth.h"
#include "../../Source/protocol/VoiceBus.h"

namespace saturn::fw
{

class MasterController : public MidiHandler
{
public:
    static constexpr int kCards = 8;
    static constexpr float kControlRate = 48000.0f;   // virtual sample rate of the engine clock
    static constexpr int kSamplesPerTick = 48;        // 1 ms

    // MIDI CC map: CC 14-51 = part parameters 0-37 in kPartParams order. Channel 1 edits the
    // Upper part, channel 2 the Lower part. Notes are accepted on any channel.
    static constexpr int kFirstParamCc = 14;

    explicit MasterController (MasterHal& h) : hal (h) {}

    void begin();              // prepares the engine, loads the patch bank, sends the full state
    void tick();               // call every 1 ms (from the main loop, not an interrupt)

    // MIDI input: feed raw bytes from DIN, or whole messages from USB.
    void midiBytes (const uint8_t* bytes, size_t n) { din.feed (bytes, n); }
    void midiMessage (uint8_t status, uint8_t data1, uint8_t data2) override;
    void midiRealtime (uint8_t byte) override;
    void midiSysex (const uint8_t* data, size_t length) override;

    // Panel / remote control
    void setParam (int part, int index, float normalised);
    float getParam (int part, int index) const { return norm[(size_t) part][(size_t) index]; }
    void setGlobal (int index, float value);   // real value, G:: index (kGlobalParams)
    float getGlobal (int index) const { return globals[(size_t) index]; }
    void loadPatch (int part, int slot);
    bool savePatch (int part, int slot, const char* name);
    int importEncore (const uint8_t* data, size_t size, int firstSlot);
    void startTune();
    void sendFullState();      // every parameter and global to the cards (power-up, card swap)

    struct CardStatus
    {
        bool present = false;
        uint8_t version = 0, status = 0;
        uint32_t lastSeenMs = 0;
        bus::TuneStatus tune[4] { bus::TuneStatus::Ok, bus::TuneStatus::Ok, bus::TuneStatus::Ok, bus::TuneStatus::Ok };
        float tuneErrorCents[4] {};
        bool tuneReported = false;
    };
    const CardStatus& card (int i) const { return cards[(size_t) i]; }
    uint32_t millis() const { return nowMs; }
    Synth& engine() { return synth; }
    PatchStore& bank() { return store; }

private:
    void applyPatch (int part);
    void applyGlobals();
    void sendGlobalsToCards();
    void handleReply (const bus::Message& m);

    MasterHal& hal;
    Synth synth;
    bus::Encoder encoder { [this] (const uint8_t* b, int n) { hal.busWrite (b, n); } };
    bus::SynthBridge bridge { encoder };
    bus::Decoder replyDecoder { [this] (const bus::Message& m) { handleReply (m); } };
    MidiParser<512> din { *this };
    PatchStore store;

    std::array<std::array<float, P::count>, 2> norm {};
    std::array<float, G::count> globals {};
    std::array<int16_t, 2> lastLfo { 32767, 32767 };
    std::array<CardStatus, kCards> cards {};
    std::array<int, 2> currentSlot { 0, 0 };
    uint32_t nowMs = 0;
    uint8_t pingSequence = 0;
    int pingCard = 0;
    bool sustain = false;
};

} // namespace saturn::fw
