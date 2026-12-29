# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Saturn 16 front panel, rear panel and chassis layout: the single source of truth.

All sizes in mm.

Front panel: front-view coordinates, origin at the bottom-left corner, x to the right, y up.
The SolidCraft model uses the same x and y; the panel's back face is at z = 0, its front face
at z = +3, and the chassis runs back to z = -300.

Rear panel: given in chassis x and y (as the front), so it lines up with the boards inside.
build.py mirrors it to a view from behind for the DXF.
"""

# --- front panel: 19" 4U, 3 mm aluminium -----------------------------------------------------
PANEL_W, PANEL_H, PANEL_T = 482.6, 177.0, 3.0
RACK_PITCH = 465.1                      # EIA-310 hole centres
RACK_X = [(PANEL_W - RACK_PITCH) / 2, PANEL_W - (PANEL_W - RACK_PITCH) / 2]
RACK_Y = [5.95, 50.4, 126.6, 171.05]    # EIA 4U hole heights less the 0.4 mm panel clearance
RACK_SLOT_W, RACK_SLOT_EXTRA = 6.4, 3.6 # 6.4 mm wide, 10 mm long

ENGRAVE_DEPTH = 0.3
FONT = "Helvetica Neue"

# (kind, x, y, size, label, label_dy)
#   hole: size = diameter; rect: size = (w, h); rrect: (w, h, r)
FRONT = []
def _f(kind, x, y, size, label=None, label_dy=None, label_h=2.6):
    FRONT.append(dict(kind=kind, x=x, y=y, size=size, label=label, label_dy=label_dy, label_h=label_h))

# left block
_f("hole", 52, 112, 7.5, "VOLUME", -12)                  # 16 mm pot, M7 bushing
_f("rect", 52, 70, (13.5, 6.5), "USB HOST", -10)         # panel-mount USB-A
_f("hole", 38, 70, 3.2); _f("hole", 66, 70, 3.2)         # its M3 screws, 28 mm apart
_f("rect", 52, 30, (19.2, 12.9), "POWER", -12)           # snap-in rocker
# display: 3.5" SPI TFT (ILI9488 class), 76 x 51 mm window
DISPLAY = dict(x=170, y=120, w=76, h=51, r=1.5)
_f("rrect", DISPLAY["x"], DISPLAY["y"], (DISPLAY["w"], DISPLAY["h"], DISPLAY["r"]))
# 8 soft encoders (EC11, M7 bushing) under the display
for i in range(8):
    _f("hole", 100 + 20 * i, 62, 7.5, str(i + 1), -11)
_f("hole", 242, 120, 7.5, "VALUE", -12)                   # value encoder
# 12 section buttons, 6 x 2, each with an LED 11 mm above
SECTIONS = ["LFO", "VCO MOD", "VCO-1", "VCO-2", "MIXER", "HPF",
            "VCF", "VCA", "ENV-1", "ENV-2", "ARP", "ASSIGN"]
SECTION_X = [295, 325, 355, 385, 415, 445]
for i, name in enumerate(SECTIONS):
    x, y = SECTION_X[i % 6], (132 if i < 6 else 92)
    _f("hole", x, y, 8.0, name, -9, 2.4)
    _f("hole", x, y + 11, 3.2)
# memory / key-mode row
MEMORY = ["UPPER", "LOWER", "WHOLE", "DUAL", "SPLIT", "WRITE", "TUNE"]
for i, name in enumerate(MEMORY):
    x = 295 + 25 * i
    _f("hole", x, 40, 8.0, name, -9, 2.4)
    _f("hole", x, 51, 3.2)

FRONT_TEXT = [  # free text: (text, x, y, height, align, bold, letter_spacing)
    ("SATURN 16", 24, 156, 8.0, "left", True, 1.2),
    ("16-VOICE POLYPHONIC SYNTHESIZER", 24, 146, 2.4, "left", False, 0.4),
    ("SECTION", 370, 158, 3.0, "center", True, 0),
    ("MEMORY / KEY MODE", 370, 64, 3.0, "center", True, 0),
]

# --- chassis ---------------------------------------------------------------------------------
DEPTH, SHEET = 300.0, 1.5
CH_X0, CH_X1 = 26.3, 456.3               # 430 mm wide, centred on the panel
CH_Y0, CH_Y1 = 3.5, 173.5                # 170 mm tall

# card cage: 9 DIN 41612 slots at 20.32 mm, centred on x = 140, backplane at z = -240
CAGE_X, SLOT_PITCH, SLOTS, Z_BACKPLANE = 140.0, 20.32, 9, -240.0
CARD_H, CARD_D = 100.0, 160.0            # Eurocard 100 x 160

# --- rear panel (chassis x, y) ---------------------------------------------------------------
REAR = []
def _r(kind, x, y, size, label=None, label_dy=None, label_h=2.6):
    REAR.append(dict(kind=kind, x=x, y=y, size=size, label=label, label_dy=label_dy, label_h=label_h))

OUTPUTS = ["MIX L", "MIX R", "UPPER L", "UPPER R", "LOWER L", "LOWER R"]
JACK_Y = 22.6                            # NMJ6HCD2 on the output board, board top at y = 15.6
for i, name in enumerate(OUTPUTS):
    _r("hole", 285 + 30 * i, JACK_Y, 11.0, name, 12)
for x, name in [(175, "MIDI IN"), (205, "MIDI OUT"), (235, "MIDI THRU")]:
    _r("hole", x, 30, 15.1, name, 13)    # DIN-5 chassis socket (Neutrik/REAN NYS325: 15.1 mm cutout)
    _r("hole", x - 11.1, 30, 2.7); _r("hole", x + 11.1, 30, 2.7)  # M2.5 flange screws, 22.2 mm: check the socket
_r("rect", 145, 30, (12.0, 11.0), "USB", 11)              # USB-B panel extension to the Teensy
_r("rect", 395, 130, (27.5, 19.5), "AC IN", 15)            # IEC C14 snap-in inlet
for k in range(7):                                          # vents behind the card cage
    _r("vslot", 70 + 22 * k, 137.5, (5.0, 20.0))
