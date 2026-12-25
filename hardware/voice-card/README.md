# Saturn 16 voice card (KiCad)

Schematics for one voice card of the Saturn 16 rack: two voices, a Pico 2 and 24 DAC channels.
Design notes, values and what to check on the breadboard: [DESIGN.md](DESIGN.md).

| File | What it is |
| --- | --- |
| [`saturn16_voicecard.pdf`](saturn16_voicecard.pdf) | All five sheets as a PDF |
| `kicad/` | The KiCad project: open `saturn16_voicecard.kicad_pro` (KiCad 7 or newer) |
| [`bom.csv`](bom.csv) | Bill of materials with a note on each part's purpose |
| `generator/` | Python that writes the KiCad files (shared code in `hardware/common`) |
| `spice/` | ngspice checks of the CV scaling and the HPF |

## Opening it

Open `kicad/saturn16_voicecard.kicad_pro` in KiCad. The project brings its own symbol and footprint
library (`Saturn16`) for the AS3109, AS2164, AD5676R, DG409 and the Pico 2 socket; everything else is
from KiCad's standard libraries.

To run KiCad's electrical rules check from a terminal (KiCad 8 or newer on macOS):

```sh
/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli sch erc \
  hardware/voice-card/kicad/saturn16_voicecard.kicad_sch
```

Rev A passes it with no violations (KiCad 10.0.9). The generator's own check
(`hardware/common/ercheck.py`, also run in CI) covers single-pin nets, clashing outputs and undriven
power pins.

## Regenerating

The schematic is generated, so changes that should last belong in `generator/build.py`:

```sh
cd hardware/voice-card
python3 generator/build.py kicad && mv kicad/bom.csv .
kicad-cli sch export netlist --format kicadxml -o /tmp/net.xml kicad/saturn16_voicecard.kicad_sch
python3 ../common/ercheck.py /tmp/net.xml kicad/flagged-nets.txt
kicad-cli sch export pdf -o saturn16_voicecard.pdf kicad/saturn16_voicecard.kicad_sch
```

If you'd rather edit in KiCad from now on, that's fine too: the generated files are ordinary
KiCad schematics. Just stop regenerating them.

Every net is joined by name labels rather than drawn wires, which keeps the generator simple.
Clicking a label in KiCad highlights the whole net.

## Datasheets used

- AS3340 VCO: [Alfa datasheet](https://www.ericasynths.lv/media/AS3340.pdf), Alfa "Tuning the AS3340" note, [Electric Druid CEM3340 designs](https://electricdruid.net/cem3340-vco-voltage-controlled-oscillator-designs/)
- AS3109 VCF: [Alfa datasheet](https://www.ericasynths.lv/media/AS3109_uGjL63a.pdf), [Electric Druid on the IR3109](https://electricdruid.net/?p=97905)
- AS2164 VCA: [Alfa datasheet](https://akizukidenshi.com/goodsaffix/AS2164.pdf), [SSI2164 datasheet](https://soundsemiconductor.com/downloads/ssi2164datasheet.pdf) (same pinout and law)
- AD5676R DAC: [Analog Devices datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/ad5672r_5676r.pdf)
- DG409 multiplexer: [Vishay datasheet](https://www.vishay.com/docs/70062/dg408.pdf)
- Raspberry Pi Pico 2: [datasheet](https://datasheets.raspberrypi.com/pico/pico-2-datasheet.pdf)
