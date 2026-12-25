// Saturn 16 voice card (RP2350A) - pin assignment.
// Provisional until the phase 2 schematics; change it here only.
#pragma once

namespace board
{
    // Voice bus from the master: SPI0 as a receive-only slave, mode 3
    constexpr unsigned kBusRx   = 16;   // SPI0 RX  (master MOSI)
    constexpr unsigned kBusCs   = 17;   // SPI0 CSn (this card's chip select)
    constexpr unsigned kBusSck  = 18;   // SPI0 SCK

    // Reply line to the master: UART0 TX through an open-drain buffer (74LVC1G07),
    // shared by all cards; a card only talks when the master pings it.
    constexpr unsigned kReplyTx = 0;
    constexpr unsigned kReplyBaud = 1000000;

    // DACs: three DAC8568 on SPI1 (mode 1, 25 MHz), one chip select each
    constexpr unsigned kDacSck  = 10;
    constexpr unsigned kDacTx   = 11;
    constexpr unsigned kDacCs[3] = { 8, 9, 12 };
    constexpr unsigned kDacBaud = 25000000;

    // Analog switches: bit 0-1 VCO-1 wave, 2-3 VCO-2 wave, 4 sync, 5 slope 24 dB
    constexpr unsigned kSwitchPins[2][6] = { { 2, 3, 4, 5, 6, 7 }, { 19, 20, 21, 22, 23, 24 } };

    // VCO square outputs (through a comparator to 3.3 V logic) for autotune:
    // voice 0 VCO-1, VCO-2, voice 1 VCO-1, VCO-2
    constexpr unsigned kVcoIn[4] = { 13, 14, 15, 29 };

    // Card number: three pins strapped to ground on the backplane, pulled up on the card
    constexpr unsigned kIdPins[3] = { 26, 27, 28 };

    constexpr unsigned kLed = 25;

    constexpr float kControlRateHz = 10000.0f;
}
