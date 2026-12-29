#!/usr/bin/env python3
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Draws the Saturn 16 app icon (1024x1024 PNG) with cairo.

A ringed planet in the panel's warm accents on a charcoal macOS-style rounded square,
with the four brand stripes and a "16" badge.
Usage: python3 make_icon.py out.png [size]
"""
import math
import sys
import cairocffi as cairo

OUT = sys.argv[1] if len(sys.argv) > 1 else "icon.png"
S = int(sys.argv[2]) if len(sys.argv) > 2 else 1024

def hexrgb(h, a=1.0):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)) + (a,)

CHAR_TOP, CHAR_BOT = hexrgb("34343a"), hexrgb("16161a")
CREAM, AMBER, ORANGE, BRICK, OCHRE = (hexrgb(c) for c in ("e9dcc3", "f0a035", "e06a2c", "c4452f", "d8b13c"))

surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, S, S)
cr = cairo.Context(surface)
cr.scale(S / 1024, S / 1024)

def squircle(x, y, w, h, r):
    # Rounded rectangle with continuous-looking corners (good enough at icon sizes)
    k = 0.62
    cr.new_path()
    cr.move_to(x + r, y)
    cr.line_to(x + w - r, y)
    cr.curve_to(x + w - r * (1 - k), y, x + w, y + r * (1 - k), x + w, y + r)
    cr.line_to(x + w, y + h - r)
    cr.curve_to(x + w, y + h - r * (1 - k), x + w - r * (1 - k), y + h, x + w - r, y + h)
    cr.line_to(x + r, y + h)
    cr.curve_to(x + r * (1 - k), y + h, x, y + h - r * (1 - k), x, y + h - r)
    cr.line_to(x, y + r)
    cr.curve_to(x, y + r * (1 - k), x + r * (1 - k), y, x + r, y)
    cr.close_path()

# macOS icon grid: 824 px body centred in 1024, with a soft drop shadow.
X, Y, W, H, R = 100, 92, 824, 824, 185

for i in range(14):  # shadow
    a = 0.035 * (1 - i / 14)
    squircle(X - i * 0.6, Y + 10 + i * 1.2, W + i * 1.2, H + i * 0.6, R)
    cr.set_source_rgba(0, 0, 0, a)
    cr.fill()

squircle(X, Y, W, H, R)
g = cairo.LinearGradient(0, Y, 0, Y + H)
g.add_color_stop_rgba(0, *CHAR_TOP)
g.add_color_stop_rgba(1, *CHAR_BOT)
cr.set_source(g)
cr.fill_preserve()
cr.save()
cr.clip()

# Fine horizontal brushing on the faceplate
for yy in range(Y, Y + H, 3):
    cr.set_source_rgba(1, 1, 1, 0.012 if (yy // 3) % 2 else 0.0)
    cr.rectangle(X, yy, W, 1)
    cr.fill()

# Warm glow behind the planet
cx, cy, pr = 512, 470, 205
glow = cairo.RadialGradient(cx, cy, pr * 0.6, cx, cy, pr * 2.1)
glow.add_color_stop_rgba(0, *hexrgb("f0a035", 0.28))
glow.add_color_stop_rgba(1, *hexrgb("f0a035", 0.0))
cr.set_source(glow)
cr.paint()

# Stars
import random
random.seed(16)
for _ in range(38):
    sx, sy = random.uniform(X + 40, X + W - 40), random.uniform(Y + 40, Y + 560)
    if math.hypot(sx - cx, sy - cy) < pr * 1.9:
        continue
    cr.arc(sx, sy, random.uniform(1.2, 3.0), 0, 2 * math.pi)
    cr.set_source_rgba(*CREAM[:3], random.uniform(0.25, 0.7))
    cr.fill()

TILT = math.radians(-18)

def ring(back):
    """Draw the ring; the back half before the planet, the front half after it."""
    ct, st = math.cos(TILT), math.sin(TILT)
    for radius, width, col, alpha in ((372, 30, OCHRE, 0.95), (330, 18, AMBER, 0.9), (298, 9, CREAM, 0.8)):
        cr.new_path()
        t0, t1 = (math.pi, 2 * math.pi) if back else (0.0, math.pi)
        steps = 120
        for i in range(steps + 1):
            t = t0 + (t1 - t0) * i / steps
            ex, ey = radius * math.cos(t), radius * 0.30 * math.sin(t)
            px, py = cx + ex * ct - ey * st, cy + ex * st + ey * ct
            if i == 0: cr.move_to(px, py)
            else: cr.line_to(px, py)
        cr.set_line_width(width)
        cr.set_line_cap(cairo.LINE_CAP_BUTT)
        cr.set_source_rgba(*col[:3], alpha * (0.6 if back else 1.0))
        cr.stroke()

ring(back=True)

# Planet with warm bands
cr.save()
cr.arc(cx, cy, pr, 0, 2 * math.pi)
cr.clip()
body = cairo.LinearGradient(cx - pr, cy - pr, cx + pr, cy + pr)
body.add_color_stop_rgba(0.0, *hexrgb("f6c063"))
body.add_color_stop_rgba(0.45, *AMBER)
body.add_color_stop_rgba(1.0, *BRICK)
cr.set_source(body)
cr.paint()
cr.translate(cx, cy)
cr.rotate(TILT)
for off, h, col, a in ((-120, 26, ORANGE, 0.55), (-62, 18, OCHRE, 0.5), (8, 34, ORANGE, 0.45), (78, 22, BRICK, 0.5), (140, 30, BRICK, 0.55)):
    cr.rectangle(-pr * 1.5, off, pr * 3, h)
    cr.set_source_rgba(*col[:3], a)
    cr.fill()
cr.identity_matrix()
cr.scale(S / 1024, S / 1024)
shade = cairo.RadialGradient(cx - pr * 0.35, cy - pr * 0.4, pr * 0.1, cx, cy, pr * 1.05)
shade.add_color_stop_rgba(0, 1, 1, 1, 0.22)
shade.add_color_stop_rgba(0.55, 0, 0, 0, 0.0)
shade.add_color_stop_rgba(1, 0, 0, 0, 0.55)
cr.set_source(shade)
cr.paint()
cr.restore()

ring(back=False)

# Brand stripes
sw, sh, gap = 150, 14, 14
sx0 = 512 - (4 * sw + 3 * gap) / 2
for i, col in enumerate((OCHRE, AMBER, ORANGE, BRICK)):
    cr.rectangle(sx0 + i * (sw + gap), 742, sw, sh)
    cr.set_source_rgba(*col)
    cr.fill()

# "SATURN 16" lettering
cr.select_font_face("DejaVu Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
cr.set_font_size(86)

def spaced_width(text, spacing):
    return sum(cr.text_extents(c)[4] for c in text) + spacing * (len(text) - 1)

word, num, spacing = "SATURN", "16", 14
total = spaced_width(word, spacing) + 34 + spaced_width(num, 6)
x = 512 - total / 2
baseline = 858
cr.set_source_rgba(*CREAM)
for ch in word:
    cr.move_to(x, baseline)
    cr.show_text(ch)
    x += cr.text_extents(ch)[4] + spacing
x += 34 - spacing
cr.set_source_rgba(*AMBER)
for ch in num:
    cr.move_to(x, baseline)
    cr.show_text(ch)
    x += cr.text_extents(ch)[4] + 6

cr.restore()

# Bevel highlight on the top edge
squircle(X + 1, Y + 1, W - 2, H - 2, R - 1)
edge = cairo.LinearGradient(0, Y, 0, Y + H)
edge.add_color_stop_rgba(0, 1, 1, 1, 0.18)
edge.add_color_stop_rgba(0.08, 1, 1, 1, 0.0)
edge.add_color_stop_rgba(1, 0, 0, 0, 0.35)
cr.set_source(edge)
cr.set_line_width(2.5)
cr.stroke()

surface.write_to_png(OUT)
print("wrote", OUT)
