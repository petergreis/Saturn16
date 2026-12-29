#!/usr/bin/env python3
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Write the front and rear panel DXFs and the SolidCraft build script from layout.py.

    python3 build.py            # writes ../dxf/*.dxf and ../solidcraft/build_chassis.ts

The DXFs have a CUT layer (outline and cutouts, 1:1 mm) and an ENGRAVE layer (legends as TEXT).
The front panel is drawn as seen from the front, the rear panel as seen from behind.
"""
import json
import os
import sys

# ezdxf writes the CLASSES section in set order, which follows Python's per-run hash seed.
# Fix the seed so the DXFs come out byte-identical on every run.
if os.environ.get("PYTHONHASHSEED") != "0":
    os.environ["PYTHONHASHSEED"] = "0"
    os.execv(sys.executable, [sys.executable] + sys.argv)

import ezdxf
from ezdxf.enums import TextEntityAlignment

import layout as L

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DXF = os.path.join(HERE, "..", "dxf")
OUT_SC = os.path.join(HERE, "..", "solidcraft")


# ---------------------------------------------------------------------------------- DXF
def _doc():
    doc = ezdxf.new("R2010", setup=True)
    doc.header["$INSUNITS"] = 4
    doc.header["$TDCREATE"] = 2461000.0   # fixed, so the output is deterministic
    doc.header["$TDUPDATE"] = 2461000.0
    doc.header["$FINGERPRINTGUID"] = "{5A7E0016-0000-4000-8000-000000000001}"
    doc.header["$VERSIONGUID"] = "{5A7E0016-0000-4000-8000-000000000002}"
    doc.layers.add("CUT", color=1)
    doc.layers.add("ENGRAVE", color=5)
    return doc


def _slot(msp, x, y, w, extra, vertical=False):
    """Stadium: two arc centres `extra` apart, width w."""
    r = w / 2
    if not vertical:
        a, b = (x, y), (x + extra, y)
        msp.add_line((a[0], y + r), (b[0], y + r), dxfattribs={"layer": "CUT"})
        msp.add_line((a[0], y - r), (b[0], y - r), dxfattribs={"layer": "CUT"})
        msp.add_arc(a, r, 90, 270, dxfattribs={"layer": "CUT"})
        msp.add_arc(b, r, 270, 90, dxfattribs={"layer": "CUT"})
    else:
        a, b = (x, y - extra / 2), (x, y + extra / 2)
        msp.add_line((x - r, a[1]), (x - r, b[1]), dxfattribs={"layer": "CUT"})
        msp.add_line((x + r, a[1]), (x + r, b[1]), dxfattribs={"layer": "CUT"})
        msp.add_arc(a, r, 180, 360, dxfattribs={"layer": "CUT"})
        msp.add_arc(b, r, 0, 180, dxfattribs={"layer": "CUT"})


def _rrect(msp, cx, cy, w, h, r):
    x0, x1, y0, y1 = cx - w / 2, cx + w / 2, cy - h / 2, cy + h / 2
    c = {"layer": "CUT"}
    msp.add_line((x0 + r, y0), (x1 - r, y0), dxfattribs=c)
    msp.add_line((x1, y0 + r), (x1, y1 - r), dxfattribs=c)
    msp.add_line((x1 - r, y1), (x0 + r, y1), dxfattribs=c)
    msp.add_line((x0, y1 - r), (x0, y0 + r), dxfattribs=c)
    if r > 0:
        msp.add_arc((x0 + r, y0 + r), r, 180, 270, dxfattribs=c)
        msp.add_arc((x1 - r, y0 + r), r, 270, 360, dxfattribs=c)
        msp.add_arc((x1 - r, y1 - r), r, 0, 90, dxfattribs=c)
        msp.add_arc((x0 + r, y1 - r), r, 90, 180, dxfattribs=c)


def _text(msp, s, x, y, h, align="center"):
    al = {"center": TextEntityAlignment.MIDDLE_CENTER, "left": TextEntityAlignment.MIDDLE_LEFT}[align]
    msp.add_text(s, height=h, dxfattribs={"layer": "ENGRAVE"}).set_placement((x, y), align=al)


def _features(msp, items, fx=lambda x: x, fy=lambda y: y):
    for it in items:
        x, y = fx(it["x"]), fy(it["y"])
        k, s = it["kind"], it["size"]
        if k == "hole":
            msp.add_circle((x, y), s / 2, dxfattribs={"layer": "CUT"})
        elif k == "rect":
            _rrect(msp, x, y, s[0], s[1], 0)
        elif k == "rrect":
            _rrect(msp, x, y, *s)
        elif k == "vslot":
            _slot(msp, x, y, s[0], s[1], vertical=True)
        if it["label"]:
            _text(msp, it["label"], x, y + it["label_dy"], it["label_h"])


def front_dxf(path):
    doc = _doc()
    msp = doc.modelspace()
    _rrect(msp, L.PANEL_W / 2, L.PANEL_H / 2, L.PANEL_W, L.PANEL_H, 0)
    for x in L.RACK_X:
        for y in L.RACK_Y:
            _slot(msp, x, y, L.RACK_SLOT_W, L.RACK_SLOT_EXTRA)
    _features(msp, L.FRONT)
    for s, x, y, h, al, _bold, _ls in L.FRONT_TEXT:
        _text(msp, s, x, y, h, al)
    _save(doc, path)


def rear_dxf(path):
    """Seen from behind: x mirrored, origin at the rear panel's bottom-left as seen from there."""
    doc = _doc()
    msp = doc.modelspace()
    w, h = L.CH_X1 - L.CH_X0, L.CH_Y1 - L.CH_Y0
    _rrect(msp, w / 2, h / 2, w, h, 0)
    _features(msp, L.REAR, fx=lambda x: L.CH_X1 - x, fy=lambda y: y - L.CH_Y0)
    _save(doc, path)


def _save(doc, path):
    """Save, then pin the values ezdxf stamps with the time, so regenerating gives the same bytes."""
    doc.saveas(path)
    with open(path) as f:
        lines = f.read().split("\n")
    pinned = {"$TDCREATE": "2461000.0", "$TDUPDATE": "2461000.0", "$TDUCREATE": "2461000.0",
              "$TDUUPDATE": "2461000.0", "$FINGERPRINTGUID": "{5A7E0016-0000-4000-8000-000000000001}",
              "$VERSIONGUID": "{5A7E0016-0000-4000-8000-000000000002}"}
    for i in range(0, len(lines) - 3, 1):
        if lines[i].strip() == "9" and lines[i + 1] in pinned:
            lines[i + 3] = pinned[lines[i + 1]]
        if lines[i].strip() == "1" and " @ " in lines[i + 1] and lines[i + 1].startswith(ezdxf.__version__):
            lines[i + 1] = "ezdxf"
    with open(path, "w") as f:
        f.write("\n".join(lines))


# ------------------------------------------------------------------------ SolidCraft script
def solidcraft_script():
    """One run_script program that builds the whole model in an empty design."""
    j = json.dumps
    out = [
        "// Saturn 16 - Copyright (C) 2026 freethinker AG",
        "// SPDX-License-Identifier: AGPL-3.0-or-later",
        "// Saturn 16 front panel and chassis. Generated by hardware/front-panel/generator/build.py:",
        "// do not edit by hand. Run in an empty SolidCraft design (run_script).",
        f"const FRONT = {j(L.FRONT)};",
        f"const FRONT_TEXT = {j(L.FRONT_TEXT)};",
        f"const REAR = {j(L.REAR)};",
        f"const W = {L.PANEL_W}, H = {L.PANEL_H}, T = {L.PANEL_T}, FONT = {j(L.FONT)};",
        f"const D = {L.DEPTH}, t = {L.SHEET}, X0 = {L.CH_X0}, X1 = {L.CH_X1}, Y0 = {L.CH_Y0}, Y1 = {L.CH_Y1};",
        f"const RX = {j(L.RACK_X)}, RY = {j(L.RACK_Y)};",
        f"const CX = {L.CAGE_X}, PITCH = {L.SLOT_PITCH}, ZBP = {L.Z_BACKPLANE};",
        r'''
function cutouts(items) {
  for (const it of items) {
    const [x, y, s] = [it.x, it.y, it.size];
    if (it.kind === "hole") sketch.circle.center({ center: [x, y], diameter: s });
    else if (it.kind === "rect") sketch.rectangle.two_point({ p0: [x - s[0] / 2, y - s[1] / 2], p1: [x + s[0] / 2, y + s[1] / 2] });
    else if (it.kind === "rrect") sketch.rectangle.rounded({ p0: [x - s[0] / 2, y - s[1] / 2], p1: [x + s[0] / 2, y + s[1] / 2], radius: s[2] });
    else if (it.kind === "vslot") sketch.slot.center_point({ center: [x, y], end: [x, y + s[1] / 2], width: s[0] });
  }
}
function legends(items) {
  for (const it of items) if (it.label)
    sketch.text({ text: it.label, at: [it.x, it.y + it.label_dy], height: it.label_h, align: "center", vertical_align: "middle", font: FONT });
}

// front panel
sketch.create({ plane: "XY", name: "Panel outline" });
sketch.rectangle.two_point({ p0: [0, 0], p1: [W, H] });
for (const x of RX) for (const y of RY) sketch.slot.center_point({ center: [x, y], end: [x + 1.8, y], width: 6.4 });
cutouts(FRONT);
sketch.finish();
solid.extrude({ sketch: "Panel outline", distance: T, operation: "new", body_name: "Front panel" }, { expect: { bodies: 1 } });
sketch.create({ plane: "XY", offset: T, name: "Legends" });
legends(FRONT);
for (const [s, x, y, h, al, bold, ls] of FRONT_TEXT)
  sketch.text({ text: s, at: [x, y], height: h, align: al, vertical_align: "middle", bold, letter_spacing: ls, font: FONT });
sketch.finish();
solid.extrude({ sketch: "Legends", distance: 0.3, direction: "negative", operation: "cut", targets: ["Front panel"], name: "Engrave legends" });

// chassis and boards (simplified sheet metal: plain plates, no flanges)
const box = (name, c, l, w, h) => solid.box({ corner: c, length: l, width: w, height: h, body_name: name, name });
box("Chassis floor", [X0, Y0, -D], X1 - X0, t, D);
box("Chassis side L", [X0, Y0, -D], t, Y1 - Y0, D);
box("Chassis side R", [X1 - t, Y0, -D], t, Y1 - Y0, D);
box("Chassis lid", [X0, Y1 - t, -D], X1 - X0, t, D);
box("Rear panel", [X0, Y0, -D], X1 - X0, Y1 - Y0, t);
box("Backplane", [CX - 100, 8, ZBP - 1.6], 200, 118, 1.6);
for (let k = 0; k < 9; k++) {
  const x = CX + (k - 4) * PITCH;
  box(`DIN41612 ${k}`, [x - 4.5, 15, ZBP], 9, 95, 8);
  box(k === 8 ? "Service card" : `Voice card ${k + 1}`, [x - 0.8, 15, ZBP + 8], 1.6, 100, 160);
}
box("Card guide L", [CX - 105, 8, ZBP], 2, 117, 168);
box("Card guide R", [CX + 103, 8, ZBP], 2, 117, 168);
box("Panel PCB", [34, 12, -16], 414, 150, 1.6);
box("Display module", [170 - 43, 120 - 30, -6], 86, 60, 6);
box("Master board", [90, 20, -45], 200, 100, 1.6);
box("PSU", [335, Y0 + t, -195], 97, 38, 159);               // Mean Well RT-65C envelope
box("Output board", [262, 14, -296], 180, 1.6, 100);
REAR.filter(it => it.kind === "hole" && it.size === 11).forEach((it, i) =>
  box(`Jack ${i + 1}`, [it.x - 6, it.y - 7, -298.5], 12, 14, 20));

// rear panel cutouts
sketch.create({ plane: "XY", offset: -D, name: "Rear cutouts" });
cutouts(REAR);
sketch.finish();
solid.extrude({ sketch: "Rear cutouts", distance: t, operation: "cut", targets: ["Rear panel"], name: "Rear cutouts" });

// colours
const named = (p, n) => Array.from({ length: n }, (_, i) => `${p}${i + 1}`);
appearance.assign({ bodies: ["Front panel"], color: "#2b2d31" });
appearance.assign({ bodies: ["Chassis floor", "Chassis side L", "Chassis side R", "Chassis lid", "Rear panel"], color: "#9aa0a6" });
appearance.assign({ bodies: [...named("Voice card ", 8), "Service card", "Panel PCB", "Master board", "Output board", "Backplane"], color: "#1f6b3a" });
appearance.assign({ bodies: [...Array.from({ length: 9 }, (_, k) => `DIN41612 ${k}`), "Card guide L", "Card guide R"], color: "#e8e2d0" });
appearance.assign({ bodies: ["PSU"], color: "#c9ccd1" });
appearance.assign({ bodies: ["Display module"], color: "#101418" });
appearance.assign({ bodies: named("Jack ", 6), color: "#111111" });
expect({ bodies: 38, bbox: { min: [0, 0, -300], max: [482.6, 177, 3] } });
''',
    ]
    return "\n".join(out)


if __name__ == "__main__":
    os.makedirs(OUT_DXF, exist_ok=True)
    os.makedirs(OUT_SC, exist_ok=True)
    front_dxf(os.path.join(OUT_DXF, "saturn16_front_panel.dxf"))
    rear_dxf(os.path.join(OUT_DXF, "saturn16_rear_panel.dxf"))
    with open(os.path.join(OUT_SC, "build_chassis.ts"), "w") as f:
        f.write(solidcraft_script())
    print("wrote dxf/saturn16_front_panel.dxf, dxf/saturn16_rear_panel.dxf, solidcraft/build_chassis.ts")
