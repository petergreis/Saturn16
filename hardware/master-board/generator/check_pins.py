# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Checks that the master board's Teensy pins carry the nets the firmware expects
(firmware/master_teensy/src/board.h). Usage: check_pins.py <netlist.xml>"""
import sys, xml.etree.ElementTree as ET
t = ET.parse(sys.argv[1]).getroot()
phys = {}
for i in range(13): phys[2 + i] = i
for i in range(9): phys[16 + i] = 24 + i
for i in range(11): phys[45 - i] = 23 - i
for i in range(9): phys[33 - i] = 41 - i
expect = {0: 'MIDI_RX', 1: 'MIDI_TX', 2: 'CS0', 3: 'CS1', 4: 'CS2', 5: 'CS3', 6: 'CS4', 9: 'CS5', 10: 'CS6', 14: 'CS7',
          7: 'REPLY_RX', 11: 'BUS_MOSI_T', 13: 'BUS_SCK_T', 22: 'TUNE', 18: 'PANEL_SDA', 19: 'PANEL_SCL',
          26: 'PANEL_MOSI1', 27: 'PANEL_SCK1', 38: 'PANEL_CS1', 39: 'PANEL_MISO1'}
got = {}
for n in t.find('nets'):
    for x in n.findall('node'):
        if x.get('ref') == 'A1': got[int(x.get('pin'))] = n.get('name').split('/')[-1]
bad = [(tp, expect[tp], got.get(pp)) for pp, tp in phys.items() if tp in expect and got.get(pp) != expect[tp]]
# and the firmware's own table
board = open(sys.argv[2]).read() if len(sys.argv) > 2 else ""
if board and "kCardCs[8] = { 2, 3, 4, 5, 6, 9, 10, 14 }" not in board:
    bad.append(("board.h", "kCardCs changed", "update check_pins.py and the schematic"))
print("Teensy pin mismatches:", bad if bad else "none")
sys.exit(1 if bad else 0)
