// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 firmware - hardware abstraction.
//
// The firmware logic (VoiceCard, MasterController, Autotune) only talks to the hardware through
// these interfaces. Each board has one implementation (firmware/card_rp2350, firmware/master_teensy),
// and firmware/sim has a simulated one so the whole system runs and is tested on a computer.
#pragma once

#include <cstdint>
#include <cstddef>

namespace saturn::fw
{

//==============================================================================
// Voice card (RP2350, 2 voices)
struct CardHal
{
    virtual ~CardHal() = default;

    // Card number 0-7, read from the slot-coding pins on the backplane connector.
    virtual int cardId() = 0;

    // DAC output: chip 0-2 (DAC8568 class, 8 channels each), channel 0-7, 16-bit code.
    virtual void writeDac (int chip, int channel, uint16_t code) = 0;
    // Called once after all writeDac calls of a control tick (e.g. to pulse LDAC).
    virtual void updateDacs() {}

    // Analog switches of one voice (see VoiceCard.h for the bit layout).
    virtual void setSwitches (int voice, uint8_t bits) = 0;

    // Frequency measurement of oscillator 0-3 (voice 0 VCO-1, VCO-2, voice 1 VCO-1, VCO-2),
    // from its square output on a timer input. startMeasure() arms a measurement over
    // `periods` periods; readMeasure() returns true once a result is ready.
    virtual void startMeasure (int osc, int periods) = 0;
    virtual bool readMeasure (int osc, float& hz) = 0;

    // Card -> master reply bytes (shared open-drain UART back to the master).
    virtual void sendReply (const uint8_t* bytes, int length) = 0;

    // Calibration storage (flash). Return false if nothing valid is stored.
    virtual bool loadCalibration (void* data, size_t size) = 0;
    virtual void saveCalibration (const void* data, size_t size) = 0;
};

//==============================================================================
// Master (Teensy 4.1)
struct MasterHal
{
    virtual ~MasterHal() = default;

    // Writes one bus frame. Byte 1 of the frame is the card number (0xFF = broadcast): assert
    // that card's chip select (or all of them) for the duration of the frame.
    virtual void busWrite (const uint8_t* frame, int length) = 0;

    // Reads bytes received on the reply line from the cards. Returns the number of bytes.
    virtual int replyRead (uint8_t* buffer, int maxLength) = 0;

    // MIDI out (DIN and/or USB).
    virtual void midiOut (const uint8_t* bytes, int length) { (void) bytes; (void) length; }

    // Patch storage (SD card). Files are small binary blobs addressed by name.
    virtual bool readFile (const char* name, uint8_t* data, size_t size, size_t& read) = 0;
    virtual bool writeFile (const char* name, const uint8_t* data, size_t size) = 0;
};

} // namespace saturn::fw
