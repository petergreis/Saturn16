# Saturn 16 output board: design notes (rev A, provisional)

The output board sits at the rear panel. It does two jobs:
- turns the four part buses from the voice cards into the six audio outputs of the spec (Mix L/R, Upper L/R, Lower L/R)
- makes the noise source that every voice's VCO-2 can select

**Status:** the schematic passes KiCad's electrical rules check with no violations (KiCad 10.0.9),
and the bus converters' stability is checked in SPICE.
Nothing has been built yet.

## Signal levels

Each voice's output VCAs drive a current onto the Upper or Lower bus. The firmware chooses the
bus by the part the voice is playing; in Whole mode every voice is on the Upper bus.

| Point | Level |
| --- | --- |
| One voice at full level, volume 0 dB | ±50 µA on its bus. The cards run the output VCAs 6 dB below unity, so that the plugin's volume range up to +6 dB still fits under the VCA's unity gain |
| After the converter (20k) | ±1 V peak per voice (about −1 dBu) |
| Clipping (NE5532 on ±15 V) | about ±13 V: 22 dB above one voice. Eight voices in phase still fit |
| Outputs | Same level, impedance-balanced, AC coupled |

## Bus inputs

The buses end here in four current-to-voltage converters (NE5532), each with 20k ∥ 330 pF in
the feedback and 100 Ω in series at the input. The bus is the virtual ground, so the voice cards'
VCAs see nearly 0 V: about 5 mV per voice across the 100 Ω.

The backplane, 16 sets of routing switches and the ribbon add capacitance to each bus node, and
that can make a converter ring. Checked in SPICE ([`spice/busconv.cir`](spice/busconv.cir),
NE5532 as a two-pole model with 10 MHz gain-bandwidth):

| Bus capacitance | 100 pF feedback, no series R | 330 pF + 100 Ω (used) |
| --- | --- | --- |
| 220 pF | 0.6 dB peaking | flat, −3 dB at 25 kHz |
| 1 nF | 4.8 dB peaking | 0.2 dB, −3 dB at 27 kHz |
| 2.2 nF | 7.7 dB peaking | 1.7 dB, −3 dB at 23 kHz |

The expected bus capacitance is 0.5 to 1 nF (16 cards with two switches each, the traces and the
ribbon). That gives at least 1 nF of margin.

## Outputs

Each of the six outputs has the same circuit:
- **Inverting stage** (NE5532, 10k / 10k). Every output stage inverts once and the converters invert once, so all six outputs are in phase. The Mix outputs sum the Upper and Lower converters.
- **AC coupling:** 22 µF non-polar, with 100k to ground after it, so plugging in a cable doesn't thump.
- **Tip:** 100 Ω build-out, which drives long cables and survives a short.
- **Ring:** 100 Ω to ground. This makes the output *impedance-balanced*: a balanced input rejects hum on the cable as it would with an active balanced driver. An unbalanced (TS) cable also works, because it simply grounds the ring.
- **Jack:** Neutrik NMJ6HCD2 6.35 mm TRS, PCB-mounted at the rear panel edge.

## Noise source

A 2N3904's base-emitter junction runs in reverse breakdown from +15 V through 100k (about
70 µA); the collector is unconnected. The noise is AC coupled, amplified ×48, then by an
adjustable stage (gain 2 to 12, 50k trimmer), and rolled off above about 30 kHz. It leaves
through 100 Ω onto the backplane NOISE line. Every voice card AC-couples it into VCO-2's
wave select.

**Set the trimmer for about 10 Vpp at NOISE.** That is the level the voice cards expect, the same as
the other waveforms. Noise level differs a lot from one transistor to the next: if the trimmer
can't reach 10 Vpp, try another 2N3904.

## Connection to the backplane (2 × 8 IDC ribbon)

| Pin | Signal | Pin | Signal |
| --- | --- | --- | --- |
| 1 | GND | 2 | UPPER_L |
| 3 | GND | 4 | UPPER_R |
| 5 | GND | 6 | LOWER_L |
| 7 | GND | 8 | LOWER_R |
| 9 | GND | 10 | NOISE |
| 11 | GND | 12 | GND |
| 13 | +15 V | 14 | −15 V |
| 15 | +15 V | 16 | −15 V |

There is a ground between every bus. Keep the ribbon short (under 30 cm).

## Not on this board yet

- **Headphone output:** optional in the spec. A small driver from Mix L/R with a volume pot would fit here.
- **Mono normalling** (Mix L only → mono sum): not done; every output is independent.
