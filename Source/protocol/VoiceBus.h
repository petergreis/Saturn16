// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 - master-to-voice-card bus protocol (no JUCE dependency).
// See docs/voice-bus-protocol.md for the full description.
//
// Frame:  0xA5 | card | type | length | payload[length] | crc8
//   card    0..7 = voice card (2 voices each), 0xFF = broadcast
//   crc8    CRC-8/ATM (poly 0x07, init 0x00) over card, type, length and payload
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <functional>
#include "../engine/Synth.h"

namespace saturn::bus
{

constexpr uint8_t kSync = 0xA5;
constexpr uint8_t kBroadcast = 0xFF;
constexpr int kMaxPayload = 32;
constexpr int kVoicesPerCard = 2;

enum class Type : uint8_t
{
    NoteOn      = 0x01, // voice, note, velocity(0-127), part, detune cents (int16), glide-from note (0xFF none)
    NoteOff     = 0x02, // voice
    Param       = 0x10, // part, param index, value (uint16, 0..65535 normalised)
    Global      = 0x11, // id, value (int16)
    Lfo         = 0x20, // part, value (int16, -32767..32767)
    TuneStart   = 0x30, // (no payload)
    TuneResult  = 0x31, // card -> master: voice, oscillator, status, cents error (int16)
    Ping        = 0x40, // sequence; the card answers with its queued replies, then Pong
    Pong        = 0x41, // card -> master: sequence, firmware version, status flags
};

// Global ids (Type::Global): one int16 value each.
enum class Global : uint8_t
{
    PitchBend     = 0,  // cents
    ModWheel      = 1,  // 0..32767
    Pressure      = 2,  // channel aftertouch, 0..32767
    GlideMs       = 3,  // portamento time in ms
    VelToVcf      = 4,  // 0..32767
    VelToVca      = 5,
    AtToVcf       = 6,
    AtToVca       = 7,
    AtToVibrato   = 8,
    MasterTune    = 9,  // cents
    AllVoicesOff  = 10, // value ignored: every envelope to idle at once
    Volume        = 11, // master volume in 0.01 dB (-6000 .. +600)
};

// Pong status flags
constexpr uint8_t kStatusTuned     = 0x01; // a valid pitch calibration is loaded
constexpr uint8_t kStatusTuning    = 0x02; // autotune is running
constexpr uint8_t kStatusCrcErrors = 0x04; // bus CRC errors since the last Pong

// TuneResult status
enum class TuneStatus : uint8_t { Ok = 0, OutOfRange = 1, NoSignal = 2 };

struct Message
{
    uint8_t card = 0;
    Type type = Type::Ping;
    uint8_t length = 0;
    std::array<uint8_t, kMaxPayload> payload {};

    int16_t i16 (int offset) const { return (int16_t) (payload[(size_t) offset] | (payload[(size_t) offset + 1] << 8)); }
    uint16_t u16 (int offset) const { return (uint16_t) (payload[(size_t) offset] | (payload[(size_t) offset + 1] << 8)); }
};

inline uint8_t crc8 (const uint8_t* data, int n, uint8_t crc = 0)
{
    for (int i = 0; i < n; ++i)
    {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (uint8_t) ((crc & 0x80) ? (crc << 1) ^ 0x07 : (crc << 1));
    }
    return crc;
}

//==============================================================================
// Builds frames and hands each finished frame's bytes to a writer (SPI, UART, file...).
class Encoder
{
public:
    using Writer = std::function<void (const uint8_t* bytes, int length)>;
    explicit Encoder (Writer w) : writer (std::move (w)) {}

    void send (uint8_t card, Type type, const uint8_t* payload, int length)
    {
        std::array<uint8_t, kMaxPayload + 5> f {};
        f[0] = kSync;
        f[1] = card;
        f[2] = (uint8_t) type;
        f[3] = (uint8_t) length;
        for (int i = 0; i < length; ++i) f[(size_t) (4 + i)] = payload[i];
        f[(size_t) (4 + length)] = crc8 (f.data() + 1, 3 + length);
        writer (f.data(), 5 + length);
    }

    void noteOn (int voice, int note, float velocity, int part, float detuneSemitones, float fromNote = -1.0f)
    {
        const int16_t cents = (int16_t) std::lround (detuneSemitones * 100.0f);
        const uint8_t from = fromNote >= 0.0f ? (uint8_t) std::clamp ((int) std::lround (fromNote), 0, 127) : 0xFF;
        const uint8_t p[] = { (uint8_t) (voice % kVoicesPerCard), (uint8_t) note,
                              (uint8_t) std::lround (std::clamp (velocity, 0.0f, 1.0f) * 127.0f), (uint8_t) part,
                              (uint8_t) (cents & 0xFF), (uint8_t) ((cents >> 8) & 0xFF), from };
        send ((uint8_t) (voice / kVoicesPerCard), Type::NoteOn, p, (int) sizeof (p));
    }

    void noteOff (int voice)
    {
        const uint8_t p[] = { (uint8_t) (voice % kVoicesPerCard) };
        send ((uint8_t) (voice / kVoicesPerCard), Type::NoteOff, p, 1);
    }

    // value01 is the parameter's normalised value (0..1).
    void param (int part, int index, float value01)
    {
        const uint16_t v = (uint16_t) std::lround (std::clamp (value01, 0.0f, 1.0f) * 65535.0f);
        const uint8_t p[] = { (uint8_t) part, (uint8_t) index, (uint8_t) (v & 0xFF), (uint8_t) (v >> 8) };
        send (kBroadcast, Type::Param, p, 4);
    }

    void lfo (int part, float value)
    {
        const int16_t v = (int16_t) std::lround (std::clamp (value, -1.0f, 1.0f) * 32767.0f);
        const uint8_t p[] = { (uint8_t) part, (uint8_t) (v & 0xFF), (uint8_t) ((v >> 8) & 0xFF) };
        send (kBroadcast, Type::Lfo, p, 3);
    }

    void global (Global id, int value)
    {
        const int16_t v = (int16_t) std::clamp (value, -32768, 32767);
        const uint8_t p[] = { (uint8_t) id, (uint8_t) (v & 0xFF), (uint8_t) ((v >> 8) & 0xFF) };
        send (kBroadcast, Type::Global, p, 3);
    }

    void tuneStart() { send (kBroadcast, Type::TuneStart, nullptr, 0); }

    void ping (uint8_t card, uint8_t sequence) { send (card, Type::Ping, &sequence, 1); }

    // Card -> master replies (card = the sending card's id)
    void tuneResult (uint8_t card, int localVoice, int osc, TuneStatus status, float errorCents)
    {
        const int16_t e = (int16_t) std::clamp ((int) std::lround (errorCents * 10.0f), -32768, 32767); // 0.1 cent
        const uint8_t p[] = { (uint8_t) localVoice, (uint8_t) osc, (uint8_t) status, (uint8_t) (e & 0xFF), (uint8_t) ((e >> 8) & 0xFF) };
        send (card, Type::TuneResult, p, 5);
    }

    void pong (uint8_t card, uint8_t sequence, uint8_t version, uint8_t status)
    {
        const uint8_t p[] = { sequence, version, status };
        send (card, Type::Pong, p, 3);
    }

private:
    Writer writer;
};

//==============================================================================
// Streaming decoder: feed it bytes in any chunking; it resynchronises on errors.
class Decoder
{
public:
    using Handler = std::function<void (const Message&)>;
    explicit Decoder (Handler h) : handler (std::move (h)) {}

    int crcErrors = 0;

    void feed (const uint8_t* data, int n) { for (int i = 0; i < n; ++i) feed (data[i]); }

    void feed (uint8_t b)
    {
        switch (state)
        {
            case State::Sync:   if (b == kSync) state = State::Card; break;
            case State::Card:   msg = {}; msg.card = b; state = State::Type; break;
            case State::Type:   msg.type = (Type) b; state = State::Length; break;
            case State::Length:
                if (b > kMaxPayload) { state = State::Sync; break; }
                msg.length = b; received = 0;
                state = b == 0 ? State::Crc : State::Payload;
                break;
            case State::Payload:
                msg.payload[(size_t) received++] = b;
                if (received == msg.length) state = State::Crc;
                break;
            case State::Crc:
            {
                uint8_t head[3] = { msg.card, (uint8_t) msg.type, msg.length };
                uint8_t crc = crc8 (head, 3);
                crc = crc8 (msg.payload.data(), msg.length, crc);
                if (crc == b) handler (msg);
                else          ++crcErrors;
                state = State::Sync;
                break;
            }
        }
    }

private:
    enum class State { Sync, Card, Type, Length, Payload, Crc };
    State state = State::Sync;
    Message msg;
    int received = 0;
    Handler handler;
};

//==============================================================================
// Connects the engine's voice events to the bus: plug into Synth::setEventSink.
class SynthBridge : public VoiceEventSink
{
public:
    explicit SynthBridge (Encoder& e) : encoder (e) {}
    void voiceStarted (int voice, int note, float velocity, int part, float detune, float fromNote) override
        { encoder.noteOn (voice, note, velocity, part, detune, fromNote); }
    void voiceReleased (int voice) override { encoder.noteOff (voice); }

private:
    Encoder& encoder;
};

} // namespace saturn::bus
