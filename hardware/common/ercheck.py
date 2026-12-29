# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Connectivity checks on a KiCad XML netlist (stand-in for ERC with KiCad 7's CLI)."""
import sys, xml.etree.ElementTree as ET, collections
t = ET.parse(sys.argv[1]).getroot()
nets = t.find('nets')
# PWR_FLAG symbols are not in the netlist: the generator lists the nets it flagged
FLAGGED = set(open(sys.argv[2]).read().split()) if len(sys.argv) > 2 else set()
problems = 0
refs = collections.Counter(c.get('ref') for c in t.find('components'))
dups = [r for r, n in refs.items() if n > 1]
if dups: print("duplicate references:", dups); problems += 1
for n in nets:
    name = n.get('name'); nodes = n.findall('node')
    real = [x for x in nodes if not x.get('ref', '').startswith('#')]
    flags = [x for x in nodes if x.get('ref', '').startswith('#FLG')]
    types = [x.get('pintype') for x in real]
    if len(real) == 1 and not name.startswith('unconnected-'):
        print(f"single pin on net {name}: {real[0].get('ref')}.{real[0].get('pin')}"); problems += 1
    outs = [x for x in real if x.get('pintype') in ('output', 'power_out')]
    if len(outs) > 1:
        print(f"{len(outs)} outputs on {name}: {[(o.get('ref'), o.get('pin')) for o in outs]}"); problems += 1
    flagged = name.split('/')[-1] in FLAGGED
    if 'power_in' in types and 'power_out' not in types and not flags and not flagged:
        print(f"power input with no source on {name}"); problems += 1
    if types and all(tp in ('input',) for tp in types):
        print(f"only inputs on {name}: {[(x.get('ref'), x.get('pin')) for x in real]}"); problems += 1
print(f"{len(nets)} nets, {sum(refs.values())} parts, {problems} problems")
sys.exit(1 if problems else 0)
