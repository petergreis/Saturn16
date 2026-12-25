# Saturn 16 output board (KiCad)

The rear-panel board: the four part buses from the voice cards become six impedance-balanced
6.35 mm outputs (Mix, Upper and Lower, each L/R), and the shared noise source for the voices.
Design notes: [DESIGN.md](DESIGN.md).

| File | What it is |
| --- | --- |
| [`saturn16_output.pdf`](saturn16_output.pdf) | Both sheets as a PDF |
| `kicad/` | The KiCad project: open `saturn16_output.kicad_pro` (KiCad 7 or newer) |
| [`bom.csv`](bom.csv) | Bill of materials |
| `generator/` | Python that writes the KiCad files (shared code in `hardware/common`) |
| `spice/` | Stability check of the bus converters (`ngspice -b busconv.cir`) |

KiCad's electrical rules check (KiCad 8 or newer):

```sh
/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli sch erc \
  hardware/output-board/kicad/saturn16_output.kicad_sch
```

Regenerating:

```sh
cd hardware/output-board
python3 generator/build.py kicad && mv kicad/bom.csv .
kicad-cli sch export netlist --format kicadxml -o /tmp/net.xml kicad/saturn16_output.kicad_sch
python3 ../common/ercheck.py /tmp/net.xml kicad/flagged-nets.txt
kicad-cli sch export pdf -o saturn16_output.pdf kicad/saturn16_output.kicad_sch
```
