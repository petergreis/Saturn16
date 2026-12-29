// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Tests the voice-bus protocol: round trip, CRC error detection, resync, and the
// engine bridge (voice events from the synth arrive as bus messages).
#include "protocol/VoiceBus.h"
#include <cstdio>
#include <vector>

using namespace saturn;

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

int main()
{
    std::vector<uint8_t> wire;
    bus::Encoder enc ([&] (const uint8_t* b, int n) { wire.insert (wire.end(), b, b + n); });

    // 1. Round trip of every message type
    enc.noteOn (5, 60, 0.8f, 1, -0.12f);
    enc.noteOff (5);
    enc.param (0, 18, 0.5f);
    enc.lfo (1, -0.25f);
    enc.tuneStart();
    enc.ping (3, 42);

    std::vector<bus::Message> got;
    bus::Decoder dec ([&] (const bus::Message& m) { got.push_back (m); });
    dec.feed (wire.data(), (int) wire.size());

    CHECK (got.size() == 6);
    CHECK (dec.crcErrors == 0);
    if (got.size() == 6)
    {
        CHECK (got[0].type == bus::Type::NoteOn && got[0].card == 2 && got[0].payload[0] == 1);
        CHECK (got[0].payload[1] == 60 && got[0].payload[2] == 102 && got[0].payload[3] == 1);
        CHECK (got[0].i16 (4) == -12);
        CHECK (got[1].type == bus::Type::NoteOff && got[1].card == 2 && got[1].payload[0] == 1);
        CHECK (got[2].type == bus::Type::Param && got[2].card == bus::kBroadcast && got[2].payload[1] == 18);
        CHECK (got[2].u16 (2) == 32768);
        CHECK (got[3].type == bus::Type::Lfo && got[3].i16 (1) == -8192);
        CHECK (got[4].type == bus::Type::TuneStart && got[4].length == 0);
        CHECK (got[5].type == bus::Type::Ping && got[5].card == 3 && got[5].payload[0] == 42);
    }

    // 1b. Messages added for the hardware: glide-from note, globals, card replies
    {
        wire.clear();
        enc.noteOn (0, 64, 1.0f, 0, 0.0f, 60.0f);
        enc.global (bus::Global::PitchBend, -150);
        enc.tuneResult (6, 1, 0, bus::TuneStatus::NoSignal, -0.34f);
        enc.pong (6, 9, 1, bus::kStatusTuned);
        std::vector<bus::Message> more;
        bus::Decoder d2 ([&] (const bus::Message& m) { more.push_back (m); });
        d2.feed (wire.data(), (int) wire.size());
        CHECK (more.size() == 4);
        if (more.size() == 4)
        {
            CHECK (more[0].length == 7 && more[0].payload[6] == 60);
            CHECK (more[1].type == bus::Type::Global && more[1].payload[0] == (uint8_t) bus::Global::PitchBend && more[1].i16 (1) == -150);
            CHECK (more[2].type == bus::Type::TuneResult && more[2].card == 6 && more[2].payload[0] == 1
                   && more[2].payload[2] == (uint8_t) bus::TuneStatus::NoSignal && more[2].i16 (3) == -3);
            CHECK (more[3].type == bus::Type::Pong && more[3].payload[0] == 9 && more[3].payload[2] == bus::kStatusTuned);
        }
    }

    // 2. A corrupted byte is rejected, and the decoder recovers for the next frame
    {
        std::vector<uint8_t> w2;
        bus::Encoder e2 ([&] (const uint8_t* b, int n) { w2.insert (w2.end(), b, b + n); });
        e2.noteOn (0, 64, 1.0f, 0, 0.0f);
        w2[5] ^= 0x10;                // corrupt the note number
        w2.push_back (0x00);          // line noise
        w2.push_back (0x37);
        e2.noteOff (0);
        std::vector<bus::Message> g2;
        bus::Decoder d2 ([&] (const bus::Message& m) { g2.push_back (m); });
        for (auto b : w2) d2.feed (b); // byte by byte
        CHECK (d2.crcErrors == 1);
        CHECK (g2.size() == 1 && g2[0].type == bus::Type::NoteOff);
    }

    // 3. Engine bridge: chords in Dual mode start voices on both halves of the rack
    {
        wire.clear();
        bus::SynthBridge bridge (enc);
        Synth synth;
        synth.prepare (48000.0f);
        synth.setEventSink (&bridge);
        synth.setKeyMode (KeyMode::Dual);
        float l[256], r[256];
        for (int n : { 60, 64, 67 }) synth.noteOn (n, 0.9f);
        synth.render (l, r, 256);
        for (int n : { 60, 64, 67 }) synth.noteOff (n);
        synth.render (l, r, 256);

        std::vector<bus::Message> g3;
        bus::Decoder d3 ([&] (const bus::Message& m) { g3.push_back (m); });
        d3.feed (wire.data(), (int) wire.size());
        int ons = 0, offs = 0, lowCards = 0, highCards = 0;
        for (auto& m : g3)
        {
            if (m.type == bus::Type::NoteOn)  { ++ons; (m.card < 4 ? lowCards : highCards)++; }
            if (m.type == bus::Type::NoteOff) ++offs;
        }
        CHECK (ons == 6 && offs == 6);
        CHECK (lowCards == 3 && highCards == 3); // Upper on cards 0-3, Lower on cards 4-7
    }

    std::printf (failures == 0 ? "protocol_test: all checks passed\n" : "protocol_test: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
