// Saturn 16 - Copyright (C) 2026 freethinker AG
// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn 16 voice card firmware - RP2350.
//
// Core 1 runs the card: it drains the bus receive ring (filled by DMA from the SPI slave),
// hands the bytes to VoiceCard, and runs VoiceCard::tick at 10 kHz, writing the 24 DAC
// channels and the analog switches. Core 0 only sends reply bytes out of the UART.
#include <cstring>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/flash.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/spi.h"
#include "hardware/sync.h"
#include "hardware/uart.h"
#include "period.pio.h"
#include "board.h"
#include "../core/VoiceCard.h"

using namespace saturn;

namespace
{
    // ---- bus receive: SPI0 slave -> DMA ring ----------------------------------------------
    constexpr unsigned kRingBits = 10;                       // 1 KB ring
    constexpr unsigned kRingSize = 1u << kRingBits;
    alignas (kRingSize) uint8_t busRing[kRingSize];
    int busDma = -1;
    unsigned busReadPos = 0;

    void busInit()
    {
        spi_init (spi0, 8000000);
        spi_set_slave (spi0, true);
        spi_set_format (spi0, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);   // mode 3: CS may stay low
        gpio_set_function (board::kBusRx,  GPIO_FUNC_SPI);
        gpio_set_function (board::kBusCs,  GPIO_FUNC_SPI);
        gpio_set_function (board::kBusSck, GPIO_FUNC_SPI);

        busDma = dma_claim_unused_channel (true);
        auto c = dma_channel_get_default_config ((uint) busDma);
        channel_config_set_transfer_data_size (&c, DMA_SIZE_8);
        channel_config_set_read_increment (&c, false);
        channel_config_set_write_increment (&c, true);
        channel_config_set_ring (&c, true, kRingBits);       // wrap the write address
        channel_config_set_dreq (&c, spi_get_dreq (spi0, false));
        // Endless transfer (RP2350 TRANS_COUNT mode 0xF): the ring never stops filling.
        dma_channel_configure ((uint) busDma, &c, busRing, &spi_get_hw (spi0)->dr,
                               (DMA_CH0_TRANS_COUNT_MODE_VALUE_ENDLESS << DMA_CH0_TRANS_COUNT_MODE_LSB) | 1u, true);
    }

    unsigned busWritePos()
    {
        return (unsigned) ((uintptr_t) dma_channel_hw_addr ((uint) busDma)->write_addr - (uintptr_t) busRing) & (kRingSize - 1);
    }

    // ---- reply line: core 1 queues, core 0 sends -------------------------------------------
    constexpr unsigned kReplySize = 512;
    uint8_t replyRing[kReplySize];
    volatile unsigned replyHead = 0, replyTail = 0;

    // ---- DACs (AD5676R) and switch shift registers (74HC595) on SPI1 ---------------------
    // AD5676R frame: 24 bits, command 0011 = write and update DAC n, 4-bit address, 16-bit data.
    // The internal 2.5 V reference is on from power-up and GAIN is strapped for 0-5 V.
    void dacWrite (unsigned chip, unsigned channel, uint16_t code)
    {
        const uint8_t b[3] = { (uint8_t) (0x30u | (channel & 7u)), (uint8_t) (code >> 8), (uint8_t) code };
        gpio_put (board::kDacCs[chip], 0);
        spi_write_blocking (spi1, b, 3);
        gpio_put (board::kDacCs[chip], 1);
    }

    // The 595s share SCK and MOSI with the DACs: they shift during DAC writes too, but only what
    // is latched counts, so the switch bits are written last in each tick and then latched.
    uint32_t switchWord = 0;
    void switchesFlush()
    {
        const uint8_t b[3] = { (uint8_t) (switchWord >> 16), (uint8_t) (switchWord >> 8), (uint8_t) switchWord };
        spi_write_blocking (spi1, b, 3);
        gpio_put (board::kSwitchLatch, 1);
        busy_wait_at_least_cycles (8);
        gpio_put (board::kSwitchLatch, 0);
    }

    void dacInit()
    {
        spi_init (spi1, board::kDacBaud);
        spi_set_format (spi1, 8, SPI_CPOL_0, SPI_CPHA_1, SPI_MSB_FIRST);   // AD5676R latches on the falling edge
        gpio_set_function (board::kDacSck, GPIO_FUNC_SPI);
        gpio_set_function (board::kDacTx,  GPIO_FUNC_SPI);
        for (unsigned cs : board::kDacCs) { gpio_init (cs); gpio_put (cs, 1); gpio_set_dir (cs, GPIO_OUT); }
        gpio_init (board::kSwitchLatch); gpio_put (board::kSwitchLatch, 0); gpio_set_dir (board::kSwitchLatch, GPIO_OUT);
        switchesFlush();   // a defined switch state straight after power-up
    }

    // ---- VCO period counters ----------------------------------------------------------------
    PIO pio = pio0;
    constexpr int kPioOverheadCycles = 3;
    struct Measure { bool armed = false; int wanted = 0, got = 0; uint64_t cycles = 0; } measures[4];

    void periodInit()
    {
        const uint offset = pio_add_program (pio, &period_program);
        for (uint sm = 0; sm < 4; ++sm)
            period_program_init (pio, sm, offset, board::kVcoIn[sm]);
    }

    //==========================================================================================
    struct Hal final : fw::CardHal
    {
        int cardId() override
        {
            int id = 0;
            for (int b = 0; b < 3; ++b) id |= (gpio_get (board::kIdPins[b]) ? 0 : 1) << b;  // strapped to ground = 1
            return id;
        }

        void writeDac (int chip, int channel, uint16_t code) override
        {
            dacWrite ((unsigned) chip, (unsigned) channel, code);
        }

        // VoiceCard bits: 0-1 VCO-1 wave, 2-3 VCO-2 wave, 4 sync, 5 slope 24 dB, 6 Lower part.
        // Hardware bits per voice (12): 0-3 wave addresses, 4 sync, 5 slope 24, 6 slope 12,
        // 7 route to Upper, 8 route to Lower, 9-11 spare. Voice 1 sits 12 bits higher.
        void setSwitches (int voice, uint8_t bits) override
        {
            const bool slope24 = bits & 0x20, lower = bits & 0x40;
            const uint32_t hw = (bits & 0x1Fu) | (slope24 ? 1u << 5 : 1u << 6) | (lower ? 1u << 8 : 1u << 7);
            const unsigned shift = voice == 0 ? 0 : 12;
            switchWord = (switchWord & ~(0xFFFu << shift)) | (hw << shift);
        }

        void updateDacs() override { switchesFlush(); }

        void startMeasure (int osc, int periods) override
        {
            pio_sm_clear_fifos (pio, (uint) osc);
            measures[osc] = { true, periods, 0, 0 };
        }

        bool readMeasure (int osc, float& hz) override
        {
            auto& m = measures[osc];
            if (! m.armed) return false;
            while (! pio_sm_is_rx_fifo_empty (pio, (uint) osc) && m.got < m.wanted)
            {
                m.cycles += 2ull * pio_sm_get (pio, (uint) osc) + kPioOverheadCycles;
                ++m.got;
            }
            if (m.got < m.wanted) return false;
            m.armed = false;
            hz = (float) ((double) clock_get_hz (clk_sys) * m.wanted / (double) m.cycles);
            return true;
        }

        void sendReply (const uint8_t* bytes, int length) override
        {
            for (int i = 0; i < length; ++i)
            {
                const unsigned next = (replyHead + 1) % kReplySize;
                if (next == replyTail) break;                  // full: drop (the master re-pings)
                replyRing[replyHead] = bytes[i];
                replyHead = next;
            }
        }

        // Calibration lives in the last 4 KB sector of flash.
        static constexpr uint32_t kCalOffset = PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE;

        bool loadCalibration (void* data, size_t size) override
        {
            std::memcpy (data, (const void*) (XIP_BASE + kCalOffset), size);
            return true;   // VoiceCard checks magic and checksum
        }

        void saveCalibration (const void* data, size_t size) override
        {
            static uint8_t page[FLASH_SECTOR_SIZE];
            std::memset (page, 0xFF, sizeof (page));
            std::memcpy (page, data, size);
            flash_safe_execute ([] (void*)
            {
                flash_range_erase (kCalOffset, FLASH_SECTOR_SIZE);
                flash_range_program (kCalOffset, page, FLASH_SECTOR_SIZE);
            }, nullptr, 1000);
        }
    };

    Hal hal;
    fw::VoiceCard card (hal);

    void core1Main()
    {
        card.begin();
        const uint32_t periodUs = (uint32_t) (1.0e6f / board::kControlRateHz);
        absolute_time_t next = get_absolute_time();
        for (;;)
        {
            // Bus bytes since the last pass
            const unsigned w = busWritePos();
            while (busReadPos != w)
            {
                const unsigned end = w > busReadPos ? w : kRingSize;
                card.receive (busRing + busReadPos, (int) (end - busReadPos));
                busReadPos = end & (kRingSize - 1);
            }

            if (absolute_time_diff_us (next, get_absolute_time()) >= 0)
            {
                card.tick (1.0f / board::kControlRateHz);
                next = delayed_by_us (next, periodUs);
            }
        }
    }
}

int main()
{
    for (unsigned pin : board::kIdPins) { gpio_init (pin); gpio_set_dir (pin, GPIO_IN); gpio_pull_up (pin); }
    gpio_init (board::kLed); gpio_set_dir (board::kLed, GPIO_OUT);

    uart_init (uart0, board::kReplyBaud);
    gpio_set_function (board::kReplyTx, UART_FUNCSEL_NUM (uart0, board::kReplyTx));

    dacInit();
    periodInit();
    busInit();

    flash_safe_execute_core_init();          // lets core 1 write calibration to flash safely
    multicore_launch_core1 (core1Main);

    for (;;)
    {
        while (replyTail != replyHead)
        {
            uart_putc_raw (uart0, (char) replyRing[replyTail]);
            replyTail = (replyTail + 1) % kReplySize;
        }
        gpio_put (board::kLed, hal.cardId() >= 0 && card.tuning());
        tight_loop_contents();
    }
}
