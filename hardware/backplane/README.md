# Saturn 16 backplane (KiCad)

Eight voice-card slots and a service slot, the rack power entry, and the ribbons to the master
and output boards. Design notes: [DESIGN.md](DESIGN.md).

| File | What it is |
| --- | --- |
| [`saturn16_backplane.pdf`](saturn16_backplane.pdf) | Both sheets as a PDF |
| `kicad/` | The KiCad project: open `saturn16_backplane.kicad_pro` (KiCad 7 or newer) |
| [`bom.csv`](bom.csv) | Bill of materials |
| `generator/` | Python that writes the KiCad files (pinouts shared in `hardware/common/pinmaps.py`) |

KiCad's electrical rules check (KiCad 8 or newer):

```sh
/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli sch erc \
  hardware/backplane/kicad/saturn16_backplane.kicad_sch
```

Checking that all four boards connect to each other (pin by pin):

```sh
cd hardware
for b in voice-card/kicad/saturn16_voicecard master-board/kicad/saturn16_master \
         output-board/kicad/saturn16_output backplane/kicad/saturn16_backplane; do
  kicad-cli sch export netlist --format kicadxml -o /tmp/$(basename $b).xml $b.kicad_sch
done
python3 common/check_interconnect.py /tmp/saturn16_voicecard.xml /tmp/saturn16_master.xml \
  /tmp/saturn16_output.xml /tmp/saturn16_backplane.xml
```
