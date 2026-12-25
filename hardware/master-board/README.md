# Saturn 16 master board (KiCad)

The Teensy 4.1 board behind the front panel: MIDI In/Out/Thru, USB device and host, the voice
bus to the cards and the front-panel connector. Design notes: [DESIGN.md](DESIGN.md).

| File | What it is |
| --- | --- |
| [`saturn16_master.pdf`](saturn16_master.pdf) | All sheets as a PDF |
| `kicad/` | The KiCad project: open `saturn16_master.kicad_pro` (KiCad 7 or newer) |
| [`bom.csv`](bom.csv) | Bill of materials |
| `generator/` | Python that writes the KiCad files (shared code in `hardware/common`) |

KiCad's electrical rules check (KiCad 8 or newer); rev A passes with no violations (KiCad 10.0.9):

```sh
/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli sch erc \
  hardware/master-board/kicad/saturn16_master.kicad_sch
```

Regenerating, as for the voice card:

```sh
cd hardware/master-board
python3 generator/build.py kicad && mv kicad/bom.csv .
kicad-cli sch export netlist --format kicadxml -o /tmp/net.xml kicad/saturn16_master.kicad_sch
python3 ../common/ercheck.py /tmp/net.xml kicad/flagged-nets.txt
kicad-cli sch export pdf -o saturn16_master.pdf kicad/saturn16_master.kicad_sch
```

## Datasheets used

- [Teensy 4.1 pinout](https://www.pjrc.com/store/teensy41.html) (PJRC)
- [MIDI 1.0 electrical specification update, 3.3 V](https://midi.org/5-pin-din-electrical-specs) (MIDI Association)
- H11L1 optocoupler (onsemi / Vishay), 74LVC2G125 and 74AHC244 (Nexperia / TI)
