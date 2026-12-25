# Saturn 16 voice bus protocol

How the master board talks to the eight voice cards in the Saturn 16 rack.
The reference implementation is [`Source/protocol/VoiceBus.h`](../Source/protocol/VoiceBus.h),
tested by [`tests/protocol_test.cpp`](../tests/protocol_test.cpp). The plugin uses the same engine,
so its voice assignment is exactly what the hardware will receive.

## Physical layer

- SPI from the master (Teensy 4.1) to the voice cards (RP2350), 4 to 8 MHz, mode 0
- One chip-select line per card on the backplane; broadcast frames assert all chip selects
- The framing below is independent of the link, so a UART or RS-485 link works unchanged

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

## Voice numbering

Voice *v* (0–15) lives on card `v / 2` as local voice `v % 2`. In Dual and Split modes the Upper part
uses voices 0–7 (cards 0–3) and the Lower part voices 8–15 (cards 4–7).

## Messages

| Type | Name | Direction | Payload |
| --- | --- | --- | --- |
| `0x01` | NoteOn | master → card | local voice, note (0–127), velocity (0–127), part (0 Upper, 1 Lower), detune in cents (int16) |
| `0x02` | NoteOff | master → card | local voice |
| `0x10` | Param | master → all | part, parameter index, value (uint16, normalised 0–65535) |
| `0x11` | Global | master → all | id, value (int16) |
| `0x20` | Lfo | master → all | part, value (int16, −32767…32767) |
| `0x30` | TuneStart | master → all | none |
| `0x31` | TuneResult | card → master | local voice, oscillator (0/1), status, error in cents (int16) |
| `0x40` | Ping | master → card | sequence |
| `0x41` | Pong | card → master | sequence, firmware version |

Parameter indices are the order of `kPartParams` in [`Source/Parameters.h`](../Source/Parameters.h)
(`P::lfoWave` = 0 … `P::env2KeyFollow` = 37). Values are the plugin's normalised parameter values, so
the card applies the same ranges and skews as the plugin.

## Timing

- Note events are sent as they happen; a NoteOn frame is 11 bytes, about 11 µs at 8 MHz.
- The LFO is broadcast at about 1 kHz per part.
- Parameter frames are sent only when a value changes; a full patch dump is 38 frames.
- Cards run their envelopes locally, so no envelope data crosses the bus.

## Open points

- Card-to-master replies (TuneResult, Pong) need a return path: SPI full duplex or a shared
  open-drain UART line. To be decided with the backplane design.
- Global message ids are not assigned yet.
