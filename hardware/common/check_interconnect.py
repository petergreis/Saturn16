# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Checks the connections between the Saturn 16 boards, from their KiCad netlists:
every backplane slot pin against the voice card's connector, the master and output ribbons
against their boards, and each slot's ID straps against its slot number.
Usage: check_interconnect.py <voice.xml> <master.xml> <output.xml> <backplane.xml>"""
import sys, xml.etree.ElementTree as ET

def pin_nets(path, ref):
    t = ET.parse(path).getroot()
    out = {}
    for n in t.find('nets'):
        name = n.get('name').split('/')[-1]
        for x in n.findall('node'):
            if x.get('ref') == ref:
                out[x.get('pin')] = None if name.startswith('unconnected-') or name.startswith('Net-(') else name
    return out

def refs_with_value(path, value):
    t = ET.parse(path).getroot()
    return [c.get('ref') for c in t.find('components') if c.find('value').text == value]

voice, master, output, back = sys.argv[1:5]
problems = []
card = pin_nets(voice, "J1")
slots = refs_with_value(back, "DIN41612 C 2x32 female")
slots.sort(key=lambda r: int(r[1:]))
for k, ref in enumerate(slots):
    bp = pin_nets(back, ref)
    for pin, cnet in card.items():
        bnet = bp.get(pin)
        if cnet == "BUS_CS":
            want = f"CSO{k}" if k < 8 else "SVC_CS"
            if bnet != want: problems.append(f"slot {k} {pin}: chip select is {bnet}, expected {want}")
        elif cnet in ("ID0", "ID1", "ID2"):
            continue
        elif cnet != bnet:
            problems.append(f"slot {k} {pin}: card has {cnet}, backplane has {bnet}")
    if k < 8:
        idpins = {"ID0": "a12", "ID1": "c12", "ID2": "a13"}
        value = sum(1 << b for b, nm in enumerate(("ID0", "ID1", "ID2")) if bp.get(idpins[nm]) == "GND")
        if value != k: problems.append(f"slot {k}: ID straps read {value}")

rename = {"SCK": "BUS_SCK", "MOSI": "BUS_MOSI"}
mrib = pin_nets(master, "J201")
brib = pin_nets(back, [r for r in refs_with_value(back, "MASTER")][0])
for pin, mnet in mrib.items():
    if rename.get(mnet, mnet) != brib.get(pin):
        problems.append(f"master ribbon pin {pin}: master {mnet}, backplane {brib.get(pin)}")
orib = pin_nets(output, refs_with_value(output, "BACKPLANE")[0])
brib = pin_nets(back, refs_with_value(back, "OUTPUT")[0])
for pin, onet in orib.items():
    if onet != brib.get(pin):
        problems.append(f"output ribbon pin {pin}: output board {onet}, backplane {brib.get(pin)}")

print(f"{len(slots)} slots, 2 ribbons checked:", "; ".join(problems) if problems else "all connections match")
sys.exit(1 if problems else 0)
