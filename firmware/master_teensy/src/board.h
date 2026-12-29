// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 master (Teensy 4.1) - pin assignment, matching hardware/master-board (rev A).
// CI checks the schematic against kCardCs (hardware/master-board/generator/check_pins.py).
#pragma once
#include <cstdint>

namespace board
{
    // Voice bus: SPI (pins 11 MOSI, 13 SCK), mode 3, 8 MHz; one chip select per card slot
    constexpr uint32_t kBusClock = 8000000;
    constexpr uint8_t kCardCs[8] = { 2, 3, 4, 5, 6, 9, 10, 14 };

    // Reply line from the cards: Serial2 RX (pin 7), 1 Mbaud, open-drain with a pull-up
    constexpr uint32_t kReplyBaud = 1000000;

    // MIDI DIN: Serial1 (pin 0 in, pin 1 out), 31250 baud
    constexpr uint32_t kMidiBaud = 31250;

    // Front panel COMPU-TUNE button (to ground)
    constexpr uint8_t kTuneButton = 22;
}
