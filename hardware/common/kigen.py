# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Tiny KiCad 7 schematic writer: symbols, label-connected nets, power symbols, text.

Connections are made the "net label" way: every pin gets a short wire stub and a label
(or a power symbol) at its end, so the generator never has to route wires.
"""
import math, uuid as _uuid, re, copy
import symlib

GRID = 2.54
_uuid_ns = _uuid.UUID("6f1d3c52-5a1e-4c1b-9d77-5a7e16000000")

def uid(*parts):
    return str(_uuid.uuid5(_uuid_ns, "/".join(str(p) for p in parts)))

def q(s): return '"' + str(s).replace('\\', '\\\\').replace('"', '\\"') + '"'
def f(x): return ("%.4f" % x).rstrip('0').rstrip('.')

# ---------------------------------------------------------------------------- symbols
class SymbolSource:
    """Resolves lib_id -> (embedded definition text, pins)."""
    def __init__(self, custom_lib_path=None, custom_name="Saturn16"):
        self.custom = {}
        self.custom_name = custom_name
        if custom_lib_path:
            tree = symlib.parse(open(custom_lib_path).read())[0]
            for e in tree[1:]:
                if isinstance(e, list) and e and e[0] == 'symbol':
                    self.custom[symlib.val(e[1])] = e
        self.used = {}

    def tree(self, lib_id):
        lib, name = lib_id.split(':')
        if lib == self.custom_name:
            return copy.deepcopy(self.custom[name]), None
        L = symlib.load_lib(lib)
        t = copy.deepcopy(L[name])
        ext = symlib.find(t, 'extends')
        if ext:  # flatten a derived symbol
            parent = copy.deepcopy(L[symlib.val(ext[0][1])])
            pname = symlib.val(parent[1])
            parent[1] = ('str', name)
            props = {symlib.val(p[1]): p for p in symlib.find(t, 'property')}
            for i, e in enumerate(parent):
                if isinstance(e, list) and e and e[0] == 'property' and symlib.val(e[1]) in props:
                    parent[i] = props[symlib.val(e[1])]
                if isinstance(e, list) and e and e[0] == 'symbol':
                    e[1] = ('str', symlib.val(e[1]).replace(pname, name, 1))
            t = parent
        return t, lib

    def pins(self, lib_id):
        t, lib = self.tree(lib_id)
        return symlib.pins(t, lib)

    def embed(self, lib_id):
        if lib_id not in self.used:
            t, _ = self.tree(lib_id)
            t[1] = ('str', lib_id)
            self.used[lib_id] = symlib.dump(t)
        return self.used[lib_id]

    def body_up(self, lib_id):
        """For power symbols: True if the graphic sits above the pin."""
        t, _ = self.tree(lib_id)
        ys = [float(x) for x in re.findall(r'\(xy [-\d.]+ ([-\d.]+)\)', symlib.dump(t))]
        return (sum(ys) / len(ys)) > 0 if ys else True

# ---------------------------------------------------------------------------- sheet
class Part:
    def __init__(self, sheet, lib_id, ref, value, x, y, rot, unit, footprint, fields):
        self.sheet, self.lib_id, self.ref, self.value = sheet, lib_id, ref, value
        self.x, self.y, self.rot, self.unit = x, y, rot, unit
        self.footprint, self.fields = footprint, fields
        self._pins = {}
        for (num, name, typ, px, py, ang, length, u) in sheet.src.pins(lib_id):
            if u in (0, unit):
                self._pins[num] = (name, typ, px, py, ang)
        self.all_pin_numbers = [p[0] for p in sheet.src.pins(lib_id)]

    def _xf(self, dx, dy):
        """lib vector (y up) -> screen vector, applying the symbol rotation (CCW on screen)."""
        sx, sy = dx, -dy
        t = math.radians(self.rot)
        c, s = round(math.cos(t)), round(math.sin(t))
        return sx * c + sy * s, -sx * s + sy * c

    def pin(self, num):
        name, typ, px, py, ang = self._pins[str(num)]
        ox, oy = self._xf(px, py)
        a = math.radians(ang + 180)                     # outward direction
        ddx, ddy = self._xf(round(math.cos(a), 6), round(math.sin(a), 6))
        return (self.x + ox, self.y + oy), (round(ddx), round(ddy))

    def pin_by_name(self, name):
        for n, v in self._pins.items():
            if v[0] == name: return n
        raise KeyError(f"{self.ref}: no pin named {name}")


class Sheet:
    def __init__(self, src, title, filename, paper="A3", project="saturn16_voicecard",
                 comments=("Voice card: 2 voices, RP2350 (Pico 2), 24 CVs",
                           "Provisional: verify on the breadboard voice before ordering boards")):
        self.src, self.title, self.filename, self.paper, self.project = src, title, filename, paper, project
        self.comments = comments
        self.parts, self.items, self.pwr_count = [], [], 0
        self.path = None   # "/<root>/<sheet>" filled in by Project
        self.connected = set()  # (ref, unit, pin)
        self.lib_ids = set()

    # -- placement
    def add(self, lib_id, ref, value, x, y, rot=0, unit=1, footprint="", **fields):
        # symbol origins on the 2.54 mm grid, so every pin lands on KiCad's connection grid
        x, y = round(x / GRID) * GRID, round(y / GRID) * GRID
        p = Part(self, lib_id, ref, value, x, y, rot, unit, footprint, fields)
        self.parts.append(p)
        self.lib_ids.add(lib_id)
        return p

    def _stub(self, part, pin, length):
        (px, py), (dx, dy) = part.pin(pin)
        ex, ey = px + dx * length, py + dy * length
        self.items.append(("wire", (px, py), (ex, ey)))
        self.connected.add((part.ref, part.unit, str(pin)))
        return (ex, ey), (dx, dy)

    def label(self, part, pin, net, glob=False, length=2.54):
        """Connect a pin to a named net with a stub and a (global) label."""
        pin = self._resolve(part, pin)
        (ex, ey), (dx, dy) = self._stub(part, pin, length)
        ang = {(1, 0): 0, (-1, 0): 180, (0, -1): 90, (0, 1): 270}[(dx, dy)]
        self.items.append(("glabel" if glob else "label", net, ex, ey, ang))

    def power(self, part, pin, net, length=2.54):
        """Connect a pin to a power net through a power symbol."""
        pin = self._resolve(part, pin)
        (ex, ey), (dx, dy) = self._stub(part, pin, length)
        lib_id = "power:" + net
        up = self.src.body_up(lib_id)
        # rotation so the symbol body points along the stub direction
        want = {(0, -1): 'up', (0, 1): 'down', (1, 0): 'right', (-1, 0): 'left'}[(dx, dy)]
        table_up = {'up': 0, 'down': 180, 'left': 90, 'right': 270}
        table_down = {'down': 0, 'up': 180, 'right': 90, 'left': 270}
        rot = (table_up if up else table_down)[want]
        self.pwr_count += 1
        self.lib_ids.add(lib_id)
        self.items.append(("power", lib_id, net, ex, ey, rot, self.pwr_count))

    def nc(self, part, pin):
        pin = self._resolve(part, pin)
        (px, py), _ = part.pin(pin)
        self.items.append(("nc", px, py))
        self.connected.add((part.ref, part.unit, str(pin)))

    def text(self, s, x, y, size=1.8, bold=False):
        self.items.append(("text", s, x, y, size, bold))

    def box(self, x1, y1, x2, y2):
        self.items.append(("rect", x1, y1, x2, y2))

    def _resolve(self, part, pin):
        pin = str(pin)
        if pin in part._pins: return pin
        return part.pin_by_name(pin)

    # -- connect helper: dict pin -> net; nets in POWER become power symbols
    POWER = {"GND", "+15V", "-15V", "+5V", "+5VA", "+3V3", "-10V"}
    def conn(self, part, mapping, glob=()):
        for pin, net in mapping.items():
            if net is None: self.nc(part, pin)
            elif net in self.POWER: self.power(part, pin, net)
            else: self.label(part, pin, net, glob=(net in glob or net.startswith("G:")) and True)

    # -- output
    def unconnected(self):
        out = []
        for p in self.parts:
            for num in p._pins:
                if (p.ref, p.unit, num) not in self.connected:
                    out.append(f"{p.ref}.{num}")
        return out

    def render(self, root_uuid, sheet_uuid, page, sheet_symbols=()):
        L = []
        L.append(f'(kicad_sch (version 20230121) (generator eeschema)')
        L.append(f'  (uuid {sheet_uuid if sheet_uuid else root_uuid})')
        L.append(f'  (paper {q(self.paper)})')
        L.append(f'  (title_block (title {q(self.title)}) (date "2026-12-25") (rev "A") (company "Saturn 16")'
                 f' (comment 1 {q(self.comments[0])}) (comment 2 {q(self.comments[1])}))')
        L.append('  (lib_symbols')
        for lid in sorted(self.lib_ids):
            L.append('    ' + self.src.embed(lid))
        L.append('  )')
        path = f"/{root_uuid}" + (f"/{sheet_uuid}" if sheet_uuid else "")
        for it in self.items:
            k = it[0]
            if k == "wire":
                (x1, y1), (x2, y2) = it[1], it[2]
                L.append(f'  (wire (pts (xy {f(x1)} {f(y1)}) (xy {f(x2)} {f(y2)})) (stroke (width 0) (type default)) (uuid {uid(self.filename, "w", x1, y1, x2, y2)}))')
            elif k in ("label", "glabel"):
                _, net, x, y, ang = it
                just = {0: "left", 180: "right", 90: "left", 270: "right"}[ang]
                if k == "label":
                    L.append(f'  (label {q(net)} (at {f(x)} {f(y)} {ang}) (fields_autoplaced) (effects (font (size 1.27 1.27)) (justify {just} bottom)) (uuid {uid(self.filename, "l", net, x, y)}))')
                else:
                    L.append(f'  (global_label {q(net)} (shape passive) (at {f(x)} {f(y)} {ang}) (fields_autoplaced) (effects (font (size 1.27 1.27)) (justify {just})) (uuid {uid(self.filename, "g", net, x, y)})'
                             f' (property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)) hide)))')
            elif k == "power":
                _, lid, net, x, y, rot, n = it
                ref = f"#PWR{self.filename[:3].upper()}{n:03d}"
                u = uid(self.filename, "p", n)
                L.append(f'  (symbol (lib_id {q(lid)}) (at {f(x)} {f(y)} {rot}) (unit 1) (in_bom yes) (on_board yes) (dnp no) (uuid {u})'
                         f' (property "Reference" {q(ref)} (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)) hide))'
                         f' (property "Value" {q(net)} (at {f(x)} {f(y + (3.2 if rot == 180 else -3.2))} 0) (effects (font (size 1.0 1.0))))'
                         f' (property "Footprint" "" (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)) hide))'
                         f' (property "Datasheet" "" (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)) hide))'
                         f' (pin "1" (uuid {uid(u, 1)}))'
                         f' (instances (project {q(self.project)} (path {q(path)} (reference {q(ref)}) (unit 1)))))')
            elif k == "nc":
                _, x, y = it
                L.append(f'  (no_connect (at {f(x)} {f(y)}) (uuid {uid(self.filename, "nc", x, y)}))')
            elif k == "text":
                _, s, x, y, size, bold = it
                b = " bold" if bold else ""
                L.append(f'  (text {q(s)} (at {f(x)} {f(y)} 0) (effects (font (size {size} {size}){b}) (justify left bottom)) (uuid {uid(self.filename, "t", x, y, s[:20])}))')
            elif k == "rect":
                _, x1, y1, x2, y2 = it
                L.append(f'  (polyline (pts (xy {f(x1)} {f(y1)}) (xy {f(x2)} {f(y1)}) (xy {f(x2)} {f(y2)}) (xy {f(x1)} {f(y2)}) (xy {f(x1)} {f(y1)}))'
                         f' (stroke (width 0.15) (type dash)) (uuid {uid(self.filename, "r", x1, y1)}))')
        for p in self.parts:
            u = uid(self.filename, "s", p.ref, p.unit)
            fields = [("Reference", p.ref, -4.5), ("Value", p.value, 4.5), ("Footprint", p.footprint, None), ("Datasheet", p.fields.pop("datasheet", "~"), None)]
            two_pin = p.lib_id in ("Device:R", "Device:C", "Device:C_Polarized", "Diode:1N4148W", "Device:D_Schottky", "Saturn16:R_Potentiometer_Trim")
            props = []
            for k2, v, dy in fields:
                hide = " hide" if dy is None else ""
                xx, yy, ang, size = p.x, p.y + (dy if dy is not None else 0), 0, 1.27
                if two_pin and (p.rot == 90 or p.lib_id in ("Diode:1N4148W", "Device:D_Schottky")):
                    # horizontal passive: reference above, value below, both horizontal
                    ang = 90 if p.rot == 90 else 0
                    yy = p.y + (-2.0 if k2 == "Reference" else 2.6)
                    size = 1.1
                props.append(f'(property {q(k2)} {q(v)} (at {f(xx)} {f(yy)} {ang}) (effects (font (size {size} {size})){hide}))')
            for k2, v in p.fields.items():
                props.append(f'(property {q(k2)} {q(v)} (at {f(p.x)} {f(p.y)} 0) (effects (font (size 1.27 1.27)) hide))')
            pins = " ".join(f'(pin {q(n)} (uuid {uid(u, n)}))' for n in p._pins)
            L.append(f'  (symbol (lib_id {q(p.lib_id)}) (at {f(p.x)} {f(p.y)} {p.rot}) (unit {p.unit}) (in_bom yes) (on_board yes) (dnp no) (uuid {u})'
                     f' {" ".join(props)} {pins}'
                     f' (instances (project {q(self.project)} (path {q(path)} (reference {q(p.ref)}) (unit {p.unit})))))')
        for (name, fn, sx, sy, w, h, su, pg) in sheet_symbols:
            L.append(f'  (sheet (at {f(sx)} {f(sy)}) (size {f(w)} {f(h)}) (fields_autoplaced) (stroke (width 0.1524) (type solid)) (fill (color 0 0 0 0.0000)) (uuid {su})'
                     f' (property "Sheetname" {q(name)} (at {f(sx)} {f(sy - 0.7)} 0) (effects (font (size 1.5 1.5)) (justify left bottom)))'
                     f' (property "Sheetfile" {q(fn)} (at {f(sx)} {f(sy + h + 0.6)} 0) (effects (font (size 1.27 1.27)) (justify left top)))'
                     f' (instances (project {q(self.project)} (path {q("/" + root_uuid)} (page {q(pg)})))))')
        if not sheet_uuid:
            L.append('  (sheet_instances (path "/" (page "1")))')
        L.append(')')
        return "\n".join(L) + "\n"
