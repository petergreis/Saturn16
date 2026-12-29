// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 master firmware - Teensy 4.1.
//
// MIDI in from DIN (Serial1), USB device (a computer) and USB host (a keyboard plugged into the
// rack), voice bus out to the 8 cards, replies back on Serial2, patches on the built-in SD card.
// MIDI THRU is done in hardware on the master board. MasterController (firmware/core) does the work; this file only
// connects it to the Teensy's peripherals and calls tick() once per millisecond.
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <USBHost_t36.h>
#include "board.h"
#include "../../core/MasterController.h"

namespace
{
    struct TeensyHal final : saturn::fw::MasterHal
    {
        void busWrite (const uint8_t* frame, int length) override
        {
            const uint8_t card = frame[1];
            SPI.beginTransaction (SPISettings (board::kBusClock, MSBFIRST, SPI_MODE3));
            for (int i = 0; i < 8; ++i)
                if (card == 0xFF || card == i) digitalWriteFast (board::kCardCs[i], LOW);
            for (int i = 0; i < length; ++i) SPI.transfer (frame[i]);
            for (int i = 0; i < 8; ++i) digitalWriteFast (board::kCardCs[i], HIGH);
            SPI.endTransaction();
        }

        int replyRead (uint8_t* buffer, int maxLength) override
        {
            int n = 0;
            while (n < maxLength && Serial2.available() > 0) buffer[n++] = (uint8_t) Serial2.read();
            return n;
        }

        void midiOut (const uint8_t* bytes, int length) override { Serial1.write (bytes, (size_t) length); }

        bool readFile (const char* name, uint8_t* data, size_t size, size_t& read) override
        {
            if (! sdReady) return false;
            File f = SD.open (name, FILE_READ);
            if (! f) return false;
            read = (size_t) f.read (data, size);
            f.close();
            return true;
        }

        bool writeFile (const char* name, const uint8_t* data, size_t size) override
        {
            if (! sdReady) return false;
            SD.remove (name);
            File f = SD.open (name, FILE_WRITE);
            if (! f) return false;
            const bool ok = f.write (data, size) == size;
            f.close();
            return ok;
        }

        bool sdReady = false;
    };

    TeensyHal hal;
    saturn::fw::MasterController master (hal);
    IntervalTimer clock1ms;

    // USB host port: keyboards and controllers, through a hub too
    USBHost usbHost;
    USBHub hub1 (usbHost);
    MIDIDevice_BigBuffer hostMidi (usbHost);
    volatile uint32_t pendingTicks = 0;

    void onTick() { ++pendingTicks; }

    template <typename Port>
    void readMidiPort (Port& port)
    {
        while (port.read())
        {
            const uint8_t type = port.getType();
            if (type == 0xF0)                    // SystemExclusive
                master.midiSysex (port.getSysExArray(), port.getSysExArrayLength());
            else if (type >= 0xF8)
                master.midiRealtime (type);
            else if (type >= 0x80 && type < 0xF0)
                master.midiMessage ((uint8_t) (type | ((port.getChannel() - 1) & 0x0F)), port.getData1(), port.getData2());
        }
    }
}

void setup()
{
    for (uint8_t cs : board::kCardCs) { pinMode (cs, OUTPUT); digitalWriteFast (cs, HIGH); }
    pinMode (board::kTuneButton, INPUT_PULLUP);
    SPI.begin();
    Serial1.begin (board::kMidiBaud);
    Serial2.begin (board::kReplyBaud);
    hal.sdReady = SD.begin (BUILTIN_SDCARD);
    usbHost.begin();

    delay (200);                 // let the cards boot
    master.begin();
    master.startTune();          // tune at power-up, as the Jupiter-8 does
    clock1ms.begin (onTick, 1000);
}

void loop()
{
    // MIDI DIN
    uint8_t buffer[64];
    int n = 0;
    while (n < (int) sizeof (buffer) && Serial1.available() > 0) buffer[n++] = (uint8_t) Serial1.read();
    if (n > 0) master.midiBytes (buffer, (size_t) n);

    readMidiPort (usbMIDI);     // USB device: a computer
    usbHost.Task();
    readMidiPort (hostMidi);    // USB host: a keyboard plugged into the rack

    // COMPU-TUNE button (falling edge)
    static bool lastButton = true;
    const bool button = digitalReadFast (board::kTuneButton);
    if (lastButton && ! button) master.startTune();
    lastButton = button;

    // Millisecond ticks (catch up if the loop was busy)
    while (pendingTicks > 0)
    {
        noInterrupts();
        --pendingTicks;
        interrupts();
        master.tick();
    }
}
