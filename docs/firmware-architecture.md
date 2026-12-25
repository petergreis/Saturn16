# Saturn 16 firmware architecture

Phase 4 of the [hardware design](https://claude.ai/artifact/KvgboU1SrY2YStrMTpLZKZ): the software
that runs on the master board (Teensy 4.1) and on the eight voice cards (RP2350). The analog voice
circuits are phase 2; where the firmware depends on them, this document says what it assumes.

## Principles

- **One engine.** The master runs the plugin's own engine (`Source/engine`) in control-only mode,
  so key modes, voice assignment, unison, portamento and the arpeggiator behave exactly as in
  the plugin. The voice cards use the plugin's patch math (`Source/Parameters.h`,
  `Source/engine/VoiceMath.h`, `Source/engine/Dsp.h`) for envelopes, pitch and filter control.
- **Logic separate from hardware.** All firmware logic lives in `firmware/core` and talks to
  the boards only through two small interfaces (`firmware/core/Hal.h`). The board folders are thin
  layers on top. The same logic runs on a computer in `firmware/sim`, where the master and all
  eight cards are tested together, including autotune against simulated VCOs.
- **Small bus traffic.** The master sends events and changes; each card computes its own
  envelopes and control voltages. No audio-rate or envelope data crosses the backplane.

```mermaid
flowchart LR
    MIDI[MIDI DIN / USB] --> M
    SD[(SD card<br/>PATCHES.S16)] <--> M
    Panel[Front panel<br/>phase 3] -.-> M
    subgraph M[Master: Teensy 4.1]
        P[MIDI parser] --> E[Engine, control-only:<br/>key modes, voice assignment,<br/>arpeggiator, LFOs]
        E --> Enc[Bus encoder]
        Dec[Reply decoder]
    end
    Enc -- "SPI 8 MHz, chip select per card" --> C0 & C1 & C7
    C0 & C1 & C7 -- "shared reply line, UART 1 Mbaud" --> Dec
    subgraph C0[Voice card 0: RP2350]
        V[Envelopes, CVs at 10 kHz] --> DAC[3 × 8-channel DAC]
        T[Autotune] --- PIO[PIO period counters]
    end
    C1[Voice card 1]
    C7[... card 7]
```

## Source layout

| Path | What it is |
| --- | --- |
| `firmware/core/Hal.h` | Hardware interfaces: `CardHal` (DACs, switches, frequency counters, reply line, flash) and `MasterHal` (bus, reply line, SD files) |
| `firmware/core/VoiceCard.*` | Voice card logic: bus messages, 2 voices, 4 envelopes, 24 CVs, autotune control |
| `firmware/core/Autotune.*` | Oscillator tuning state machine |
| `firmware/core/CvMap.h` | Musical units to DAC codes; pitch calibration table; flash record |
| `firmware/core/MasterController.*` | Master logic: MIDI, engine, parameters, patches, card status |
| `firmware/core/MidiParser.h` | MIDI byte stream parser (running status, real-time, SysEx) |
| `firmware/core/PatchStore.*` | 128-patch bank on the SD card; Encore JP-8 import |
| `firmware/card_rp2350/` | RP2350 board layer (Pico SDK): SPI slave + DMA ring, DAC8568 driver, PIO period counters, flash |
| `firmware/master_teensy/` | Teensy 4.1 board layer (Arduino): SPI, UARTs, USB MIDI, SD, 1 ms timer |
| `firmware/sim/firmware_test.cpp` | Master + 8 cards + simulated VCOs, run on a computer |

## Master (Teensy 4.1)

A 1 ms timer sets a flag; the main loop reads MIDI (DIN, USB device and USB host) and calls
`MasterController::tick()` once per elapsed millisecond. Nothing heavy runs in interrupts.

Each tick:

1. **Engine:** `Synth::runControl(48)` advances a virtual 48 kHz clock by 1 ms. It runs the
   arpeggiator, both part LFOs and a cheap model of each voice's ENV-2 (one step per millisecond),
   so voice assignment knows which voices are free, releasing or held, as in the plugin.
   Voice starts and releases come out of the engine's event sink as NoteOn / NoteOff frames.
2. **LFO:** each part's LFO value is broadcast when it changed (at most 1 kHz per part).
   The LFO delay is per voice, so the cards apply it.
3. **Replies:** bytes from the reply line are decoded; Pongs update the card status table and
   TuneResults are stored per oscillator.
4. **Ping:** every 10 ms one card is pinged in turn.

**MIDI implementation**

| Message | Effect |
| --- | --- |
| Note on / off (any channel) | Played through the engine (key mode, arpeggiator) |
| CC 1 | Mod wheel (vibrato depth), sent to the cards |
| CC 14–51 | Part parameters 0–37 (`kPartParams` order); channel 1 = Upper, channel 2 = Lower |
| CC 64 | Sustain (handled on the master) |
| CC 120 / 123 | All sound off (voices to idle at once) / all notes off (release) |
| Program change | Loads a patch from the bank: channel 1 into Upper, channel 2 into Lower |
| Pitch bend | ±2 semitones, sent to the cards |
| Channel pressure | Sent to the cards (routed by the aftertouch amounts) |
| Poly pressure | Master only for now (no bus message yet) |
| Clock, Start | Arpeggiator clock when set to MIDI ("Host" also follows MIDI clock) |
| SysEx | Encore JP8MK patch dumps are stored in the bank at their own numbers |

**Patches.** `PATCHES.S16` on the SD card holds 128 patches; each stores the 38 part parameters
as normalised 16-bit values, the same values the bus carries, so a patch needs no conversion
between the plugin, the master and the cards. The file has a header and a checksum; a damaged
or missing file leaves a bank of Init patches. A Jupiter-8 bank from an Encore JP8MK kit can be
sent over MIDI or imported from a file (`importEncore`); its patches are named `JP-8 A11` to `JP-8 B88`.

**Power-up:** load the bank, load patch 1 into both parts, send the full state to every card,
start a tune (as the Jupiter-8 does).

## Voice card (RP2350)

**Cores.** Core 1 runs the card: it drains the bus ring buffer into `VoiceCard::receive()`
and calls `VoiceCard::tick()` every 100 µs (10 kHz). Core 0 only empties the reply queue into the
UART and blinks the LED while tuning. The bus is received by DMA into a 1 KB ring, so no byte is
lost even while core 1 is busy with a tick.

**Each tick, per voice:**

1. ENV-1 and ENV-2, with key follow (same `Envelope` as the plugin, one step per tick).
2. Portamento (glide from the note in the NoteOn frame) and the LFO delay fade.
3. Control values in musical units, as in the plugin voice: VCO-1 and VCO-2 pitch (note, range,
   fine tune, bend, vibrato, LFO and ENV-1 pitch mod, VCO-2 LOW FREQ), pulse width, mixer
   levels, cross mod depth, HPF and VCF cutoff (knob law, key follow, velocity, aftertouch,
   LFO, envelope), resonance and the two output VCAs (ENV-2, velocity, tremolo, pan).
4. DAC codes through `CvMap.h`, then 12 DAC writes; after both voices, the 24 switch bits are
   shifted into three 74HC595s on the same SPI lines and latched.

24 DAC writes of 24 bits plus 24 switch bits at 25 MHz take about 25 µs per tick, a quarter of
the tick.

**CV scaling contract** (to be met by the phase 2 circuit; see `firmware/core/CvMap.h`):

| CV | Code 0 | Full scale | Notes |
| --- | --- | --- | --- |
| VCO pitch | MIDI note −24 (2.04 Hz) | 14 octaves higher | Linear in octaves; autotune absorbs scale and offset errors |
| Pulse width | 0 % duty | 100 % | |
| VCA channels (AS2164) | unity gain | 100 dB down (off) | AS2164 is −33 mV/dB; levels, cross mod, resonance, outputs |
| HPF / VCF cutoff | 20 Hz | 11 octaves higher | Linear in octaves |
| Cross mod | | | At unity gain VCO-2 swings VCO-1 by ±3 octaves |

**Switches per voice:** VCO-1 wave (2 bits) and VCO-2 wave (2 bits) to the DG409 address
lines, hard sync, 24 dB slope, and the part the voice plays (its outputs go to the Upper or
Lower bus). While tuning, both pulse widths are set to 50 %.

## Autotune

Started by the master (power-up, COMPU-TUNE button) with a broadcast TuneStart. Every card
tunes its four oscillators at the same time, each on its own PIO period counter:

1. Silence the voice (output VCAs and cross mod off, sync off).
2. For each of 11 reference notes, C0 to C10 (16 Hz to 16.7 kHz): set the code the current
   table predicts, wait 3 ms, measure for about 20 ms (at least 2 periods, at most 256), and
   correct the code: a Newton step from the table's slope first, then secant steps from the
   last two measurements. Stop within 0.1 cent, or after 8 tries.
3. Store the table in the last flash sector (magic, version, checksum), queue one TuneResult per
   oscillator, and report them at the next Ping.

Between reference notes the code is interpolated with a cubic curve, so the gentle bend of a
real exponential converter at high frequencies is followed. In the simulation (VCOs with ±3 %
scale error, ±1 semitone offset and 7–14 % high-frequency droop) a full tune takes 2.1 seconds,
the reference notes end within 0.2 cent, and every note from C0 to C8 within 1.3 cents
(3 cents up to C9). A dead oscillator reports "no signal" and keeps its old calibration.

The period counter (`firmware/card_rp2350/period.pio`) counts 2-cycle loops between rising
edges, so at 150 MHz it resolves 13 ns per period; averaging many periods gives far better than
0.1 cent.

## Building and testing

See [`firmware/README.md`](../firmware/README.md). CI builds the card firmware with the Pico SDK,
builds and links the master firmware against the Teensy core, and runs `firmware_test` on all three
desktop platforms.

## Open points

- **Voice card hardware:** the schematic ([hardware/voice-card](../hardware/voice-card/README.md)) fixes
  the DAC (AD5676R), the switch drive (3 × 74HC595), the card's pins and the CV scaling above; it
  is provisional until one voice has been built and measured. The master's pins
  (`firmware/master_teensy/src/board.h`) wait for the master board schematic.
- **Filter calibration:** the VCF cutoff uses the nominal scale. A later version can tune each
  filter by measuring its self-oscillation, like the VCOs.
- **Poly aftertouch** is handled on the master but has no bus message yet.
- **Background tuning** of idle voices (the spec's option) is not implemented; tune at power-up
  and on demand.
- **Front panel** (phase 3): display, encoders and buttons call `setParam`, `setGlobal`,
  `loadPatch`, `savePatch` and `startTune` on the master.
- **Master board:** [hardware/master-board](../hardware/master-board/README.md) has the schematic;
  MIDI THRU is a hardware copy of MIDI IN there, so the firmware doesn't forward MIDI.
