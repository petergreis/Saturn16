// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 firmware - MIDI byte stream parser (running status, real-time bytes anywhere,
// SysEx collected into a buffer). One parser per input (DIN, USB).
#pragma once

#include <cstdint>
#include <cstddef>

namespace saturn::fw
{

struct MidiHandler
{
    virtual ~MidiHandler() = default;
    // Channel messages: status includes the channel; data2 is 0 for 2-byte messages.
    virtual void midiMessage (uint8_t status, uint8_t data1, uint8_t data2) = 0;
    // Real-time: 0xF8 clock, 0xFA start, 0xFB continue, 0xFC stop
    virtual void midiRealtime (uint8_t byte) { (void) byte; }
    // Complete SysEx message including F0 and F7.
    virtual void midiSysex (const uint8_t* data, size_t length) { (void) data; (void) length; }
};

template <size_t SysexCapacity = 512>
class MidiParser
{
public:
    explicit MidiParser (MidiHandler& h) : handler (h) {}

    void feed (const uint8_t* bytes, size_t n) { for (size_t i = 0; i < n; ++i) feed (bytes[i]); }

    void feed (uint8_t b)
    {
        if (b >= 0xF8) { handler.midiRealtime (b); return; }

        if (b == 0xF0) { sysexLength = 0; inSysex = true; sysexOverflow = false; addSysex (b); return; }
        if (inSysex)
        {
            if (b == 0xF7)
            {
                addSysex (b);
                if (! sysexOverflow) handler.midiSysex (sysex, sysexLength);
                inSysex = false;
                return;
            }
            if (b < 0x80) { addSysex (b); return; }
            inSysex = false;                  // status byte ends an unterminated SysEx
        }

        if (b >= 0x80)
        {
            if (b >= 0xF0) { status = 0; return; }   // system common: not used, clears running status
            status = b;
            count = 0;
            return;
        }

        if (status == 0) return;               // data without status
        data[count++] = b;
        const int needed = (status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0 ? 1 : 2;
        if (count == needed)
        {
            handler.midiMessage (status, data[0], needed == 2 ? data[1] : 0);
            count = 0;                         // running status
        }
    }

private:
    void addSysex (uint8_t b)
    {
        if (sysexLength < SysexCapacity) sysex[sysexLength++] = b;
        else sysexOverflow = true;
    }

    MidiHandler& handler;
    uint8_t status = 0;
    uint8_t data[2] {};
    int count = 0;
    bool inSysex = false, sysexOverflow = false;
    uint8_t sysex[SysexCapacity] {};
    size_t sysexLength = 0;
};

} // namespace saturn::fw
