# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Layout helpers shared by the Saturn 16 board generators: reference numbering, rows of
two-pin parts joined by net labels, ICs with a pin -> net map, decoupling."""
import kigen

R0805 = "Resistor_SMD:R_0805_2012Metric"
C0805 = "Capacitor_SMD:C_0805_2012Metric"
C1206 = "Capacitor_SMD:C_1206_3216Metric"
SOD123 = "Diode_SMD:D_SOD-123"
TRIM = "Potentiometer_THT:Potentiometer_Bourns_3296W_Vertical"

BOM = []   # (ref, value, footprint, note)
FLAGS = [] # nets with a PWR_FLAG (for ercheck.py)

class Refs:
    def __init__(self, base): self.n = {}; self.base = base
    def __call__(self, prefix):
        self.n[prefix] = self.n.get(prefix, 0) + 1
        return f"{prefix}{self.base + self.n[prefix]}"

class Grid:
    """Places horizontal 2-pin parts in rows: NET_A --[part]-- NET_B."""
    def __init__(self, sheet, refs, x, y, dy=7.62):
        self.s, self.refs, self.x, self.y, self.dy = sheet, refs, x, y, dy
    def _row(self):
        y = self.y; self.y += self.dy; return y
    def gap(self, n=1): self.y += self.dy * n
    def title(self, t):
        self.y += 2.54
        self.s.text(t, self.x - 22, self.y, 1.5, True); self.y += 3.81
    def two(self, kind, value, a, b, fp, note="", glob=()):
        y = self._row()
        lib = {"R": "Device:R", "C": "Device:C", "D": "Diode:1N4148W"}[kind]
        ref = self.refs(kind)
        p = self.s.add(lib, ref, value, self.x, y, rot=0 if kind == "D" else 90, footprint=fp)
        g = set(glob)
        for pin, net in (("1", a), ("2", b)):
            if net in kigen.Sheet.POWER: self.s.power(p, pin, net)
            else: self.s.label(p, pin, net, glob=net in g)
        BOM.append((ref, value, fp, note))
        return p
    def R(self, value, a, b, note="", fp=R0805, glob=()): return self.two("R", value, a, b, fp, note, glob)
    def C(self, value, a, b, note="", fp=C0805, glob=()): return self.two("C", value, a, b, fp, note, glob)
    def D(self, a, k, note=""):
        # 1N4148W: pin 1 = K, pin 2 = A
        return self.two("D", "1N4148W", k, a, SOD123, note)
    def trim(self, value, a, wiper_and_end, note=""):
        """Trimmer used as a variable resistor: pin 1 = a, pins 2 and 3 joined."""
        y = self._row() + 1.27
        ref = self.refs("RV")
        p = self.s.add("Saturn16:R_Potentiometer_Trim", ref, value, self.x, y, rot=90, footprint=TRIM)
        for pin, net in (("1", a), ("3", wiper_and_end)):
            if net in kigen.Sheet.POWER: self.s.power(p, pin, net)
            else: self.s.label(p, pin, net)
        # wiper joined to pin 3 with a short wire
        (wx, wy), _ = p.pin("2"); (ex, ey), (dx, dy) = p.pin("3")
        ex2 = ex + dx * 2.54
        for a_, b_ in (((wx, wy), (wx, wy - 1.27)), ((wx, wy - 1.27), (ex2, wy - 1.27)), ((ex2, wy - 1.27), (ex2, ey))):
            self.s.items.append(("wire", a_, b_))
        self.s.connected.add((p.ref, p.unit, "2"))
        self.y += 2.54
        BOM.append((ref, value, TRIM, note))


def ic(sheet, refs, lib_id, value, x, y, mapping, fp, note="", glob=(), unit=1, ref=None, rot=0):
    ref = ref or refs("U")
    p = sheet.add(lib_id, ref, value, x, y, rot=rot, unit=unit, footprint=fp)
    g = set(glob)
    for pin, net in mapping.items():
        if net is None: sheet.nc(p, pin)
        elif net in kigen.Sheet.POWER: sheet.power(p, pin, net)
        else: sheet.label(p, pin, net, glob=net in g)
    if unit == 1: BOM.append((ref, value, fp, note))
    return ref


def decouple(grid, nets, note="decoupling"):
    for n in nets: grid.C("100n", n, "GND", note)

