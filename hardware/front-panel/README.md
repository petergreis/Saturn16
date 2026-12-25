# Saturn 16 front panel and chassis (rev A)

A 19-inch, 4U rack front panel, a rear panel, and a fit check of every board in a 300 mm deep
chassis.

![Front panel](images/front_panel_top.png)

![Chassis with the lid off](images/chassis_fit.png)

![Rear](images/chassis_rear.png)

## Files

| File | What it is |
| --- | --- |
| `generator/layout.py` | Every cutout, legend and board position. Edit this, nothing else. |
| `generator/build.py` | Writes the DXFs and the SolidCraft script from the layout. |
| `generator/check_layout.py` | Checks that each cutout is inside its panel, clear of the rack ears and chassis walls, with at least 2 mm of metal between neighbours. Runs in CI. |
| `dxf/saturn16_front_panel.dxf` | Front panel, seen from the front, 1:1 mm. Layer `CUT`: outline and cutouts. Layer `ENGRAVE`: legends. |
| `dxf/saturn16_rear_panel.dxf` | Rear panel, seen from behind, same layers. |
| `solidcraft/build_chassis.ts` | Builds the whole model in an empty SolidCraft design (`run_script`). |

After editing the layout:

```sh
cd hardware/front-panel/generator
python3 check_layout.py && python3 build.py   # needs: pip install ezdxf==1.4.5
```

CI regenerates both DXFs and the script and fails if the committed files differ.

## Front panel

3 mm aluminium, 482.6 × 177 mm, four slots per side on the EIA-310 hole pitch (465.1 mm).
Legends are engraved 0.3 mm deep in the model; for a printed or UV-printed panel, use the
`ENGRAVE` layer as artwork instead.

| Control | Part | Hole |
| --- | --- | --- |
| Display | 3.5" SPI TFT, 320 × 480 (ILI9488 class) | 76 × 51 mm window, R1.5 |
| 8 soft encoders, value encoder | EC11 with M7 bushing | Ø7.5 |
| Volume | 16 mm pot, M7 bushing | Ø7.5 |
| 12 section buttons, 7 memory / key-mode buttons | 8 mm round-cap tact switches on the panel PCB | Ø8.0 |
| Button LEDs | 3 mm LEDs on the panel PCB | Ø3.2 |
| USB host (MIDI keyboards) | Panel-mount USB-A, M3 screws 28 mm apart | 13.5 × 6.5 |
| Power | Snap-in rocker | 19.2 × 12.9 |

Section buttons: LFO, VCO MOD, VCO-1, VCO-2, MIXER, HPF, VCF, VCA, ENV-1, ENV-2, ARP, ASSIGN.
Pressing one shows that section on the display and maps its parameters to encoders 1 to 8.
Memory row: UPPER, LOWER, WHOLE, DUAL, SPLIT, WRITE, TUNE (COMPU-TUNE).

## Rear panel

| Item | Part | Hole |
| --- | --- | --- |
| Outputs: Mix L/R, Upper L/R, Lower L/R | Neutrik NMJ6HCD2, on the output board | Ø11 |
| MIDI In, Out, Thru | DIN-5 chassis socket, e.g. Neutrik/REAN NYS325 | Ø15.1, M2.5 screws at 22.2 mm |
| USB (computer, USB MIDI) | Panel-mount USB-B extension to the Teensy's micro-USB | 12 × 11 |
| AC in | IEC C14 snap-in inlet | 27.5 × 19.5 |
| Vents | 7 slots behind the card cage | 5 × 25 |

Check the DIN socket's flange screw spacing and the USB extension's cutout against the parts
you buy before you cut metal.

## Inside the chassis

All in the model, with no collisions between any boards, cards, the PSU or the jacks (SolidCraft
interference check). The only overlaps are the corners of the plain sheet-metal plates, which
would be folds or flanges on a real chassis.

| Part | Position |
| --- | --- |
| Panel PCB | 414 × 150 mm, 16 mm behind the front panel (EC11 bodies and tact switches fit in front of it) |
| Master board | 200 × 100 mm, behind the panel PCB on standoffs, 45 mm behind the panel |
| Card cage | 8 voice cards and the service card (Eurocard 100 × 160) at 20.32 mm pitch, centred 140 mm from the left panel edge. The backplane is 240 mm behind the panel; the cards end 72 mm behind it, leaving 27 mm to the master board. |
| Output board | 180 × 100 mm, flat on the floor at the rear right; the jacks come through the rear panel |
| PSU | Mean Well RT-65C envelope (159 × 97 × 38 mm, +5 / +15 / −15 V), floor, right side |

## Not done yet

- The panel PCB schematic (display, encoders, buttons, LEDs on the master board's panel header).
- Sheet-metal detail: flanges, bends, fixings and the lid's vent pattern. The chassis here is a
  space check, not a drawing to fabricate from.
- Knobs and button caps in the model.
