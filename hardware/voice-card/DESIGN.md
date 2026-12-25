# Saturn 16 voice card: design notes (rev A, provisional)

Two Jupiter-8-style voices on one Eurocard (100 × 160 mm), as in the
[hardware spec](https://claude.ai/artifact/KvgboU1SrY2YStrMTpLZKZ). This file explains every value in the
schematic and says what still has to be confirmed on the breadboard. The firmware side is
[`docs/firmware-architecture.md`](../../docs/firmware-architecture.md); the two must agree, and the
numbers below are the ones in [`firmware/core/CvMap.h`](../../firmware/core/CvMap.h).

**Status:** the schematics are complete and connected, and the control-voltage scaling has been
checked in SPICE. Nothing has been built yet. Build one voice on a breadboard before ordering boards
(step 1 of the build order); the items under "Check on the breadboard" are where a first prototype is
most likely to need changes.

## Sheets

| Sheet | Contents |
| --- | --- |
| Power and backplane | DIN 41612 connector, bulk decoupling, +5 VA regulator for the DACs, −10 V reference, Pico 2 supply |
| Control | Raspberry Pi Pico 2, three AD5676R DACs, three 74HC595 for the analog switches, reply-line driver |
| Voice 0, Voice 1 | Two AS3340 VCOs, wave shaping and selection, AS2164 VCAs, VCA-based HPF, AS3109 VCF, output VCAs, slope/sync/routing switches |

## Changes from the phase 1 spec

| Spec | Schematic | Why |
| --- | --- | --- |
| DAC8568 or AD5676 class DAC | **AD5676R** | Separate logic supply (VLOGIC), so it talks to the 3.3 V RP2350 directly; internal 2.5 V reference on at power-up; 24-bit SPI frame |
| RP2350 on the card | **Pico 2 module** on sockets | Flash, crystal, regulator and USB are done; easy to replace; DIY-friendly |
| Switches from spare GPIO | **3 × 74HC595** on the DAC SPI lines | 24 switch lines from one extra pin |
| 2 × DG409 per voice | 2 × DG409 + **2 × DG412** per voice | The DG409's two sections share address lines, so one wave select needs a whole DG409; the DG412s switch the slope, sync and the routing of each voice to the Upper or Lower bus |
| | 4 × TL074 per card | wave shaping, mixer, HPF, CV scaling |

## Control voltages

All CVs come from 16-bit DACs, 0–5 V (AD5676R, internal 2.5 V reference, GAIN strapped high).
The firmware writes them 10,000 times a second.

| CV | Circuit | Scaling | SPICE check |
| --- | --- | --- | --- |
| VCO pitch | DAC → 1k → 100 nF → 34.8k (0.1 %) → AS3340 pin 15 | 35.8k gives 0.357 V/oct: 14 octaves over 0–5 V. 1.2 M from −10 V moves code 0 to about 2 Hz | 13.96 octaves over the range, offset −0.83 octave |
| Pulse width | DAC → 1k / 10 nF → pin 5 | 0–5 V = 0–100 % (AS3340 spec) | |
| VCA gains (levels, cross mod, resonance, outputs) | DAC → 1k → VC, 2.49k + 100 nF to ground | With the AS2164 VC pin's own 10k: 0–3.33 V = 0 to −101 dB at −33 mV/dB | |
| HPF cutoff | op-amp summer: 100k from the DAC, 274k from −10 V, 43.7k feedback | Vc = 1.60 V − 0.437 × Vdac: 6 dB per octave on the AS2164 | cutoff within 2 % of 20 × 2^oct Hz from 20 Hz to 5 kHz |
| VCF cutoff | op-amp summer: 75k from the DAC, 453k from −10 V, 100k feedback; then 16.9k + 500 Ω trim over 560 Ω +3300 ppm/K | −19 mV/oct at the AS3109 VC pin, 0 V at 250 Hz | within 1.2 mV (0.06 octave) of target from 20 Hz to 41 kHz |

The SPICE decks are in [`spice/`](spice/) (`ngspice -b hpf.cir`, `ngspice -b cv.cir`).

## Blocks

**VCOs (AS3340).** Standard Alfa/Curtis application circuit:
- VEE from −15 V through 820 Ω, so the on-chip zener holds about −6.5 V.
- Tempco network: RT 5.6k on pin 2 and RZ 18k plus a 10k trimmer on pin 1, both to VEE (Alfa tuning note).
- Rs 1.5k plus a 500 Ω trimmer on pin 14 for 1 V/oct at 100k.
- Reference current: 1.5 M from +15 V into pin 13 (10 µA).
- Stability networks: 470 Ω + 10 nF on pins 13 and 15.
- Timing capacitor: 1 nF C0G.
- 1 µF on the soft-sync pin.

Autotune corrects scale and offset, so the trimmers only need to be roughly right. The tempco
trim matters most, because autotune cannot follow drift between tunes.

**Wave shaping.** Every waveform reaches the wave-select mux at about 10 Vpp, centred on 0 V:
- **Saw:** AC coupled.
- **Triangle:** AC coupled, then ×2.
- **Pulse:** the open-emitter output (47k pull-down), AC coupled, then divided from 13.7 V to 10 Vpp.
- **VCO-2 sine:** the triangle through a soft diode clipper (two strings of two 1N4148), then ×4. This gives a sine with some 2nd and 3rd harmonic, like the Jupiter-8's (measured in Jup-8 V at −34 and −30 dB).
- **VCO-2 fourth input:** the backplane noise.

**Wave select (DG409).** One per oscillator, so each has its own address lines. Inputs follow the
firmware's wave order (VCO-1: triangle, saw, pulse, square; VCO-2: sine, saw, pulse, noise).
Square and pulse are the same output; the firmware sets 50.5 % width for square.

**Cross mod.** VCO-2's selected wave goes through 165k into an AS2164 channel. The channel's
output current goes straight into VCO-1's summing node (pin 15). At unity gain ±5 V gives ±30 µA,
which is ±3 octaves. This matches `kXmodOctavesAtUnity` in the firmware.

**Hard sync.** VCO-1's saw is AC coupled through 1 nF, and its falling edge makes a negative spike.
A DG412 switch passes the spike to VCO-2's hard-sync input (pin 6).

**Mixer.** Two AS2164 channels with 30k inputs. Their output currents are summed into a TL074
current-to-voltage stage (30k with 100 pF).

**HPF.** A one-pole high-pass filter built from an AS2164 channel and two op-amp sections:
- The VCA, inside an integrator with 1 nF, makes a low-pass of −input whose cutoff is the VCA gain × 5.3 kHz.
- A summer outputs −(in − low-pass).
- The DC gain doesn't depend on the VCA gain.
- SPICE confirms the cutoff law and that the loop is stable (the AS2164 passes current in the same direction it receives it).

**VCF (AS3109).**
- **Stages:** each stage takes 68k from the previous stage's output and 68k from its own output, with 240 pF C0G on its C pin. That gives 250 Hz per stage at VC = 0, the datasheet's test condition.
- **Input:** 100k from the HPF, which sets how hard the filter is driven.
- **Resonance:** stage 4 is inverted by an op-amp and fed back through 15k and an AS2164 channel into stage 1. At unity gain k = 68k / 15k = 4.5, which is the engine's full-resonance value. The firmware sends the same resonance law as the plugin.
- **Slope:** a DG412 pair picks stage 2 (12 dB) or stage 4 (24 dB).

**Output VCAs.** Two AS2164 channels (left and right, so each voice can be panned). The filter
output reaches them through 33k (±3.4 V gives ±100 µA). Their output currents go through DG412
switches onto the Upper or Lower bus on the backplane. Those buses must be virtual-ground summing
inputs on the output board.

**Control.**
- **Pico 2 pins:**
  - GP16–18: bus input (100 Ω series resistors)
  - GP0: reply line, through a 74LVC1G07 open-drain buffer
  - GP10/11: SPI1, shared by the DACs and the shift registers
  - GP8, GP9, GP12: DAC chip selects
  - GP13: shift-register latch
  - GP14, 15, 19, 20: VCO counter inputs, each fed from the pulse output through 47k and clamped by a BAT54S
  - GP26–28: slot number (10k pull-ups; the backplane straps them to ground)
- **Shift-register bits:** 12 per voice. Bits 0–3 are the wave addresses, then sync, slope 24, slope 12, route Upper, route Lower; 3 bits are spare. Voice 1 starts at bit 12.

**Power.**
- ±15 V and +5 V come from the backplane.
- +5 VA for the DACs comes from an L78M05 off +15 V (about 30 mA).
- −10 V comes from an LM4040-10 shunt reference with 4.99k from −15 V (1 mA). The VCO offsets and both filter CV summers use it.
- The Pico 2 is powered from +5 V through an SS14 Schottky diode, so USB can power it while you program it.

## Backplane connector (DIN 41612 type C, rows a and c)

| Rows | a | c |
| --- | --- | --- |
| 1–2 | +15 V | +15 V |
| 3 | GND | GND |
| 4–5 | −15 V | −15 V |
| 6 | GND | GND |
| 7 | +5 V | +5 V |
| 8 | GND | GND |
| 9 | BUS_SCK | GND |
| 10 | BUS_MOSI | GND |
| 11 | BUS_CS (this slot) | REPLY |
| 12 | ID0 | ID1 |
| 13 | ID2 | GND |
| 14 | NOISE | GND |
| 15 | UPPER_L | UPPER_R |
| 16 | GND | GND |
| 17 | LOWER_L | LOWER_R |
| 18, 32 | GND | GND |
| 19–31 | free | free |

## Check on the breadboard

These items came from datasheets that give no application values, or are judgement calls.
They are the first things to measure on one voice:

1. **AS3109 stage polarity and resonance sign.** The datasheet doesn't show the stage wiring. The
   design assumes inverting stages with local feedback, as in Roland's IR3109 circuits. If the
   filter oscillates without resonance, or resonance doesn't build up, drop the resonance
   inverter (or move the local feedback).
2. **VCF drive.** 100k at the input. Raise it for a cleaner filter or lower it for more grit.
3. **Resonance limiting.** Nothing limits self-oscillation except the stages themselves. If it
   sounds harsh, try clipping diodes in the feedback, or an AS3080 OTA for resonance (spec risk
   table).
4. **AS3340 tempco trim (RZ).** Follow the Alfa tuning note, then check the drift over 30 minutes.
5. **Sine shaper.** Check the harmonics against Jup-8 V's sine (2nd at −34 dB, 3rd at −30 dB) and adjust the 10k into the diodes.
6. **AS2164 VC divider.** It relies on the VC pin's internal 10k (SSI2164 datasheet). If the
   levels law is off, buffer the VC lines.
7. **Pulse width at 5 V.** The AD5676R's output is rail to rail from a 5 V supply, so the top codes
   may compress slightly. Only PW above 98 % is affected.

## Next steps

1. Breadboard one voice: VCO, wave shaping, mixer, HPF, VCF and VCA, driven from a DAC dev board or a Pico 2 running the card firmware.
2. Run KiCad's electrical rules check (instructions in [README.md](README.md)) and fix anything it reports.
3. Lay out the PCB: 4 layers with solid ground. Keep the VCOs away from the regulator, and the DAC outputs short.
4. Build the master board and backplane (the output board sums the part buses into the audio outputs).
