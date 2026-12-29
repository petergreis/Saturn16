// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 voice card - pin assignment, matching hardware/voice-card (schematic rev A).
// The card carries a Raspberry Pi Pico 2 module; GP numbers are the RP2350's.
#pragma once

namespace board
{
    // Voice bus from the master: SPI0 as a receive-only slave, mode 3 (100 R series resistors)
    constexpr unsigned kBusRx   = 16;   // SPI0 RX  (master MOSI)
    constexpr unsigned kBusCs   = 17;   // SPI0 CSn (this slot's chip select)
    constexpr unsigned kBusSck  = 18;   // SPI0 SCK

    // Reply line to the master: UART0 TX into a 74LVC1G07 open-drain buffer, shared by all
    // cards; a card only talks when the master pings it.
    constexpr unsigned kReplyTx = 0;
    constexpr unsigned kReplyBaud = 1000000;

    // DACs: three AD5676R on SPI1 (data latched on the falling edge: mode 1), 25 MHz
    constexpr unsigned kDacSck  = 10;
    constexpr unsigned kDacTx   = 11;
    constexpr unsigned kDacCs[3] = { 8, 9, 12 };
    constexpr unsigned kDacBaud = 25000000;

    // Analog switches: three 74HC595 chained on the DAC SPI lines, latched by this pin.
    // 24 bits, 12 per voice (see VoiceCard.h and the control sheet).
    constexpr unsigned kSwitchLatch = 13;

    // VCO pulse outputs (47k + BAT54S clamp) for autotune:
    // voice 0 VCO-1, VCO-2, voice 1 VCO-1, VCO-2
    constexpr unsigned kVcoIn[4] = { 14, 15, 19, 20 };

    // Slot number: three pins strapped to ground on the backplane, 10k pull-ups on the card
    constexpr unsigned kIdPins[3] = { 26, 27, 28 };

    constexpr unsigned kLed = 25;       // on the Pico 2 module

    constexpr float kControlRateHz = 10000.0f;
}
