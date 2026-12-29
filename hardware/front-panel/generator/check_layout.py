#!/usr/bin/env python3
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Sanity checks on layout.py: every cutout inside its panel, clear of the rack ears and the
chassis walls, and at least MIN_WEB of metal between any two cutouts."""
import itertools
import sys

import layout as L

MIN_WEB = 2.0          # mm of material between neighbouring cutouts
RACK_EAR = 15.9        # the rack rail covers this much of each panel end
CHASSIS_CLEAR = 3.0    # front-panel parts must sit this far inside the chassis walls (behind them)


def bbox(it):
    x, y, s = it["x"], it["y"], it["size"]
    if it["kind"] == "hole":
        r = s / 2
        return (x - r, y - r, x + r, y + r)
    if it["kind"] in ("rect", "rrect"):
        return (x - s[0] / 2, y - s[1] / 2, x + s[0] / 2, y + s[1] / 2)
    if it["kind"] == "vslot":
        return (x - s[0] / 2, y - s[1] / 2 - s[0] / 2, x + s[0] / 2, y + s[1] / 2 + s[0] / 2)
    raise ValueError(it["kind"])


def gap(a, b):
    """Clearance between two cutouts (exact for two circles, box clearance otherwise)."""
    if a["kind"] == b["kind"] == "hole":
        d = ((a["x"] - b["x"]) ** 2 + (a["y"] - b["y"]) ** 2) ** 0.5
        return d - a["size"] / 2 - b["size"] / 2
    A, B = bbox(a), bbox(b)
    dx = max(B[0] - A[2], A[0] - B[2], 0)
    dy = max(B[1] - A[3], A[1] - B[3], 0)
    if dx == 0 and dy == 0:
        return -min(A[2] - B[0], B[2] - A[0], A[3] - B[1], B[3] - A[1])
    return (dx * dx + dy * dy) ** 0.5


def check(name, items, x0, y0, x1, y1):
    errs = []
    for it in items:
        b = bbox(it)
        if b[0] < x0 or b[1] < y0 or b[2] > x1 or b[3] > y1:
            errs.append(f"{name}: {it['kind']} at ({it['x']}, {it['y']}) leaves the area {x0, y0, x1, y1}")
    for a, b in itertools.combinations(items, 2):
        g = gap(a, b)
        if g < MIN_WEB:
            errs.append(f"{name}: {a['kind']} ({a['x']}, {a['y']}) and {b['kind']} ({b['x']}, {b['y']}): web {g:.2f} mm")
    return errs


errs = []
errs += check("front", L.FRONT, max(RACK_EAR, L.CH_X0 + CHASSIS_CLEAR), L.CH_Y0 + CHASSIS_CLEAR,
              min(L.PANEL_W - RACK_EAR, L.CH_X1 - CHASSIS_CLEAR), L.CH_Y1 - CHASSIS_CLEAR)
errs += check("rear", L.REAR, L.CH_X0 + L.SHEET + 2, L.CH_Y0 + L.SHEET + 2,
              L.CH_X1 - L.SHEET - 2, L.CH_Y1 - L.SHEET - 2)
for e in errs:
    print(e)
print(f"layout: {len(L.FRONT)} front and {len(L.REAR)} rear cutouts, {len(errs)} problems")
sys.exit(1 if errs else 0)
