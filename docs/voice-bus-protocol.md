# Saturn 16 voice bus protocol

How the master board talks to the eight voice cards in the Saturn 16 rack.
The reference implementation is [`Source/protocol/VoiceBus.h`](../Source/protocol/VoiceBus.h),
tested by [`tests/protocol_test.cpp`](../tests/protocol_test.cpp) and, with the real firmware on
both ends, by [`firmware/sim/firmware_test.cpp`](../firmware/sim/firmware_test.cpp). The plugin uses
the same engine, so its voice assignment is exactly what the hardware will receive.

## Physical layer

- **Master to cards:** SPI from the master (Teensy 4.1) to the voice cards (RP2350), 8 MHz,
  **mode 3** (the RP2350's SPI slave needs chip select toggled between bytes in modes 0 and 1,
  but not in mode 3). Receive only on the cards: there is no MISO line.
- One chip-select line per card on the backplane; broadcast frames assert all chip selects.
- **Cards to master:** one shared reply line, a UART at 1 Mbaud. Each card drives it through an
  open-drain buffer; a pull-up on the master board holds it high. A card only transmits in
  answer to a Ping addressed to it, so two cards never talk at once.
- The framing below is independent of the link, so a UART or RS-485 link works unchanged.

## Frame format

| Byte | Field | Notes |
| --- | --- | --- |
| 0 | Sync | Always `0xA5` |
| 1 | Card | `0`–`7` = voice card, `0xFF` = broadcast |
| 2 | Type | Message type, see below |
| 3 | Length | Payload length, 0–32 |
| 4… | Payload | Little-endian multi-byte values |
| last | CRC-8 | CRC-8/ATM (polynomial `0x07`, initial value `0x00`) over Card, Type, Length and Payload |

A receiver that sees a bad CRC or an impossible length drops the frame and waits for the next `0xA5`.
Replies use the same format, with Card set to the sending card's number.

## Voice numbering

Voice *v* (0–15) lives on card `v / 2` as local voice `v % 2`. In Dual and Split modes the Upper part
uses voices 0–7 (cards 0–3) and the Lower part voices 8–15 (cards 4–7).

## Messages

| Type | Name | Direction | Payload |
| --- | --- | --- | --- |
| `0x01` | NoteOn | master → card | local voice, note (0–127), velocity (0–127), part (0 Upper, 1 Lower), detune in cents (int16), glide-from note (`0xFF` = none) |
| `0x02` | NoteOff | master → card | local voice |
| `0x10` | Param | master → all | part, parameter index, value (uint16, normalised 0–65535) |
| `0x11` | Global | master → all | id, value (int16), see below |
| `0x20` | Lfo | master → all | part, value (int16, −32767…32767) |
| `0x30` | TuneStart | master → all | none |
| `0x31` | TuneResult | card → master | local voice, oscillator (0/1), status, remaining error (int16, 0.1 cent) |
| `0x40` | Ping | master → card | sequence |
| `0x41` | Pong | card → master | sequence, firmware version, status flags |

Parameter indices are the order of `kPartParams` in [`Source/Parameters.h`](../Source/Parameters.h)
(`P::lfoWave` = 0 … `P::env2KeyFollow` = 37). Values are the plugin's normalised parameter values; the
cards turn them into real values with `denormalise()` from the same file, which `plugin_smoke`
checks against JUCE's own parameter ranges.

**Global ids**

| Id | Name | Value |
| --- | --- | --- |
| 0 | PitchBend | cents |
| 1 | ModWheel | 0–32767 |
| 2 | Pressure | channel aftertouch, 0–32767 |
| 3 | GlideMs | portamento time in ms |
| 4–8 | VelToVcf, VelToVca, AtToVcf, AtToVca, AtToVibrato | amounts, 0–32767 |
| 9 | MasterTune | cents |
| 10 | AllVoicesOff | value ignored; every envelope goes idle at once |
| 11 | Volume | master volume in 0.01 dB; the cards run their output VCAs 6 dB down so +6 dB fits |

**Ping and replies.** The master pings one card every 10 ms, so each card is seen every 80 ms.
The card answers with any queued replies (TuneResults after a tune) followed by a Pong. Pong
status flags: `0x01` a valid calibration is loaded, `0x02` autotune is running, `0x04` the card
has seen CRC errors since the last Pong. A card that has not answered for 500 ms is marked absent.

**TuneResult status:** 0 = OK, 1 = out of range (the DAC ran out before the pitch was reached),
2 = no signal (no edges on the timer input). A failed oscillator keeps its previous calibration.

## Timing

- Note events are sent as they happen; a NoteOn frame is 12 bytes, 12 µs at 8 MHz.
- The LFO is sent once per millisecond per part, only when its value changed.
- Parameter frames are sent only when a value changes; a full patch is 38 frames.
- Cards run their envelopes locally, so no envelope data crosses the bus.
- Measured in the simulation with both LFOs running and no keys held: 2,100 frames and
  133 kbit/s, under 2 % of the bus.
