# Saturn 16 backplane: design notes (rev A, provisional)

The backplane sits at the back of the card cage. It holds:
- eight voice-card slots and a service slot
- the power entry from the rack supply
- the ribbon headers to the master board (behind the front panel) and the output board (at the rear panel)

**Status:** the schematic passes KiCad's electrical rules check with no violations (KiCad 10.0.9).
A check compares it with the other three boards' netlists ([`hardware/common/check_interconnect.py`](../common/check_interconnect.py), run in CI). Nothing has been built yet.

## Slots

DIN 41612 type C female connectors, rows a and c, on a 20.32 mm (0.8 inch) pitch for 4U
Eurocard guides. The pinout is defined once in [`hardware/common/pinmaps.py`](../common/pinmaps.py);
the voice card and the backplane are both generated from that table.

Every slot gets the same lines:
- **Power:** ±15 V, +5 V and GND
- **Voice bus:** clock and data from the master
- **Reply line:** shared, open drain
- **NOISE:** from the output board
- **Part buses:** UPPER L/R and LOWER L/R, back to the output board

What differs per slot:

| Pin | Slot n |
| --- | --- |
| a11 | its own chip select CSOn from the master |
| a12, c12, a13 | ID0, ID1, ID2: grounded for each 1 bit of n, open for 0 (the card has pull-ups). Slot 0 has none grounded, slot 7 all three |

The check confirms that slots 0–7 read IDs 0–7 and use chip selects CSO0–CSO7.

**Service slot:** a ninth slot with all the shared lines, for a test card or an extender. Its chip
select and ID pins go to four solder jumpers, open by default, so an empty or populated service
slot does nothing. To test a card there, close all four jumpers (chip select of card 7, ID 7)
and leave slot 7 empty.

Each slot has 100 nF on +15 V, −15 V and +5 V next to its connector.

## Power entry

A 5-way screw terminal from the rack supply (pin 1: +15 V, 2: GND, 3: −15 V, 4: +5 V, 5: GND).

| Rail | Resettable fuse (hold) | Bulk capacitor | Expected load |
| --- | --- | --- | --- |
| +15 V | 1.5 A | 470 µF | about 1.2 A (8 cards at about 150 mA, plus the output board) |
| −15 V | 1.5 A | 470 µF | about 1.2 A |
| +5 V | 1.1 A | 220 µF | about 0.6 A (8 Pico 2 boards and the master's Teensy) |

The supply currents are estimates: measure them on the first voice card and adjust the fuses.

A green LED on each rail shows that it is present.

**Ground:** join the analog and digital grounds at one point, at the power entry (the spec's
star point). Lay out the backplane with a solid ground plane: the part buses are current
signals into a virtual ground, so they tolerate pickup well, but they should still run between
ground pins and away from the bus clock.

## Ribbons

| Header | To | Carries |
| --- | --- | --- |
| 2 × 10 | master board | bus clock and data, CSO0–CSO7, the reply line; +5 V to the master |
| 2 × 8 | output board | UPPER L/R and LOWER L/R (each between grounds), NOISE; ±15 V to the output board |

Both pinouts come from `pinmaps.py`, the same table the master and output boards use.

## Check before ordering

1. **Card pitch:** 20.32 mm assumes 0.8-inch spacing between card guides. Check it against the card cage you buy and the height of the tallest parts on the voice card (the trimmers).
2. **Bus signal quality:** the clock and data run past nine connectors. The master has 33 Ω series resistors. If the clock rings at the far slots, add an RC termination (100 Ω + 100 pF to ground) at the end of the backplane.
3. **Fuse values**, once the real supply currents are measured.
