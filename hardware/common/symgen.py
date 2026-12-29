# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Draws simple rectangular KiCad symbols (pins on the left and right) for project libraries."""
import math

def q(s): return '"' + s + '"'

def symbol(name, ref, value, footprint, datasheet, desc, left, right, width=15.24, top=(), bottom=()):
    """left/right: lists of (number, name, type) from top to bottom; None = gap."""
    rows = max(len(left), len(right))
    y0 = math.ceil((rows + 1) / 2) * 2.54     # pins stay on the 2.54 mm grid
    h = 2 * y0
    hw = width / 2
    out = [f'  (symbol {q(name)} (pin_names (offset 1.016)) (in_bom yes) (on_board yes)',
           f'    (property "Reference" {q(ref)} (at {-hw} {y0 + 1.27} 0) (effects (font (size 1.27 1.27)) (justify left bottom)))',
           f'    (property "Value" {q(value)} (at {-hw} {-y0 - 1.27} 0) (effects (font (size 1.27 1.27)) (justify left top)))',
           f'    (property "Footprint" {q(footprint)} (at 0 0 0) (effects (font (size 1.27 1.27)) hide))',
           f'    (property "Datasheet" {q(datasheet)} (at 0 0 0) (effects (font (size 1.27 1.27)) hide))',
           f'    (property "ki_description" {q(desc)} (at 0 0 0) (effects (font (size 1.27 1.27)) hide))',
           f'    (symbol "{name}_0_1" (rectangle (start {-hw} {y0}) (end {hw} {-y0}) (stroke (width 0.254) (type default)) (fill (type background))))',
           f'    (symbol "{name}_1_1"']
    for side, pins in (("L", left), ("R", right)):
        for i, p in enumerate(pins):
            if p is None: continue
            num, pname, typ = p
            y = y0 - 2.54 * (i + 1)
            if side == "L":
                out.append(f'      (pin {typ} line (at {-hw - 2.54} {y:.2f} 0) (length 2.54) (name {q(pname)} (effects (font (size 1.27 1.27)))) (number {q(num)} (effects (font (size 1.27 1.27)))))')
            else:
                out.append(f'      (pin {typ} line (at {hw + 2.54} {y:.2f} 180) (length 2.54) (name {q(pname)} (effects (font (size 1.27 1.27)))) (number {q(num)} (effects (font (size 1.27 1.27)))))')
    out.append('    )')
    out.append('  )')
    return "\n".join(out)

