# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Generates the Saturn 16 backplane KiCad project.

Run:  python3 build.py <output folder>      (the repository keeps its output in ../kicad)
Eight voice-card slots plus a service slot (DIN 41612 type C, female), power entry with
resettable fuses, and the ribbon headers to the master and output boards.
Design notes: hardware/backplane/DESIGN.md.
"""
import json, os, sys, csv
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common"))
import kigen, pinmaps
from layout import BOM, FLAGS, Refs, Grid, ic, decouple, R0805, C0805, C1206

OUT = sys.argv[1] if len(sys.argv) > 1 else "kicad"
PROJECT = "saturn16_backplane"
MC = ("Backplane: 8 voice-card slots + service slot, power entry", "Provisional (rev A): see hardware/backplane/DESIGN.md")
SLOT_FP = "Connector_DIN:DIN41612_C_2x32_Female_Vertical_THT"
CP10 = "Capacitor_THT:CP_Radial_D10.0mm_P5.00mm"

os.makedirs(OUT, exist_ok=True)
std = kigen.SymbolSource()
extra = []
for lid, name in {"Connector:DIN41612_02x32_AC": "DIN41612_02x32_AC", "Device:Polyfuse": "Polyfuse"}.items():
    t, _ = std.tree(lid); t[1] = ("str", name); extra.append("  " + kigen.symlib.dump(t))
with open(os.path.join(OUT, "Saturn16.kicad_sym"), "w") as fh:
    fh.write("(kicad_symbol_lib (version 20220914) (generator saturn16_mklib)\n" + "\n".join(extra) + "\n)\n")
src = kigen.SymbolSource(os.path.join(OUT, "Saturn16.kicad_sym"))

def slots_sheet():
    s = kigen.Sheet(src, "Saturn 16 backplane - slots", "slots.kicad_sch", paper="A1", project=PROJECT, comments=MC)
    refs = Refs(0)
    s.text("VOICE-CARD SLOTS  (DIN 41612 type C female, rows a and c; pinout in hardware/common/pinmaps.py)", 25, 22, 3.0, True)
    s.text("Slot n gets chip select CSOn from the master. Its slot number is strapped on ID0-ID2: a grounded pin reads 1, an open pin 0 (the card has pull-ups).", 25, 30, 1.8)
    for k in range(9):
        x = 45 + k * 85
        if k < 8:
            ids = tuple("GND" if (k >> b) & 1 else None for b in range(3))
            m = pinmaps.voice_slot(cs=f"CSO{k}", ids=ids)
            title, note = f"SLOT {k}", f"voice card {k} (voices {2*k}, {2*k+1})"
        else:
            m = pinmaps.voice_slot(cs="SVC_CS", ids=("SVC_ID0", "SVC_ID1", "SVC_ID2"))
            title, note = "SERVICE SLOT", "test or extender card: close JP1-JP4 to make it card 7 (leave slot 7 empty)"
        s.text(title, x - 20, 52, 2.2, True)
        ref = refs("J")
        ic(s, refs, "Saturn16:DIN41612_02x32_AC", "DIN41612 C 2x32 female", x, 105, m, SLOT_FP, note,
           glob={"BUS_SCK", "BUS_MOSI", "REPLY", "NOISE", "UPPER_L", "UPPER_R", "LOWER_L", "LOWER_R"} | {f"CSO{i}" for i in range(8)}, ref=ref)
    # service slot jumpers
    s.text("SERVICE SLOT JUMPERS  (open by default: the service slot is inert)", 25, 175, 2.0, True)
    for i, (a, b, note) in enumerate([("SVC_CS", "CSO7", "chip select of card 7"), ("SVC_ID0", "GND", "ID bit 0"),
                                      ("SVC_ID1", "GND", "ID bit 1"), ("SVC_ID2", "GND", "ID bit 2")]):
        jp = refs("JP")
        p = s.add("Jumper:SolderJumper_2_Open", jp, "open", 60 + i * 50, 195, rot=0,
                  footprint="Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm")
        for pin, net in (("1", a), ("2", b)):
            if net in kigen.Sheet.POWER: s.power(p, pin, net)
            else: s.label(p, pin, net, glob=net.startswith("CSO"))
        BOM.append((jp, "solder jumper", "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm", note))
    s.text("Each slot: 100 nF on +15 V, -15 V and +5 V next to the connector", 25, 215, 2.0, True)
    gr = Grid(s, refs, 60, 225)
    for k in range(9):
        if k == 4: gr = Grid(s, refs, 250, 225)
        for net in ("+15V", "-15V", "+5V"):
            gr.C("100n", net, "GND", f"slot {k}" if k < 8 else "service slot") if net != "-15V" else gr.C("100n", "GND", net, f"slot {k}" if k < 8 else "service slot")
    return s

def power_sheet():
    s = kigen.Sheet(src, "Saturn 16 backplane - power and ribbons", "power.kicad_sch", paper="A3", project=PROJECT, comments=MC)
    refs = Refs(100)
    s.text("POWER ENTRY  (from the rack supply: +15 V, -15 V at about 1.5 A each; +5 V at about 0.6 A)", 20, 20, 2.2, True)
    j = refs("J")
    p = s.add("Connector:Screw_Terminal_01x05", j, "POWER IN", 40, 60,
              footprint="TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-5-5.08_1x05_P5.08mm_Horizontal")
    for pin, net in (("1", "P15_IN"), ("3", "N15_IN"), ("4", "P5_IN")):
        s.label(p, pin, net)
    s.power(p, "2", "GND"); s.power(p, "5", "GND")
    BOM.append((j, "POWER IN", "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-5-5.08_1x05_P5.08mm_Horizontal",
                "1 +15 V, 2 GND, 3 -15 V, 4 +5 V, 5 GND"))
    for i, net in enumerate(["P15_IN", "N15_IN", "P5_IN"]):
        f = s.add("power:PWR_FLAG", f"#FLG0{i+1}", "PWR_FLAG", 30 + i * 15, 90); s.label(f, "1", net); FLAGS.append(net)
    for i, net in enumerate(["+15V", "-15V", "+5V", "GND"]):
        f = s.add("power:PWR_FLAG", f"#FLG1{i+1}", "PWR_FLAG", 30 + i * 15, 110); s.power(f, "1", net); FLAGS.append(net)
    s.text("Resettable fuses", 90, 42, 1.8, True)
    for i, (a, b, val, note) in enumerate([("P15_IN", "+15V", "1.5A hold", "+15 V"), ("N15_IN", "-15V", "1.5A hold", "-15 V"),
                                           ("P5_IN", "+5V", "1.1A hold", "+5 V")]):
        fr = refs("F")
        p = s.add("Saturn16:Polyfuse", fr, val, 110, 55 + i * 15, rot=90, footprint="Fuse:Fuse_1812_4532Metric")
        s.label(p, "1", a)
        if b in kigen.Sheet.POWER: s.power(p, "2", b)
        BOM.append((fr, val, "Fuse:Fuse_1812_4532Metric", f"resettable fuse, {note}"))
    gr = Grid(s, refs, 180, 45)
    gr.title("Bulk capacitors")
    for net, val in (("+15V", "470u 25V"), ("+5V", "220u 10V")):
        c = refs("C")
        p = s.add("Device:C_Polarized", c, val, gr.x, gr.y, rot=90, footprint=CP10)
        s.power(p, "1", net); s.power(p, "2", "GND"); gr.gap(); BOM.append((c, val, CP10, "bulk"))
    c = refs("C")
    p = s.add("Device:C_Polarized", c, "470u 25V", gr.x, gr.y, rot=90, footprint=CP10)
    s.power(p, "1", "GND"); s.power(p, "2", "-15V"); gr.gap(); BOM.append((c, "470u 25V", CP10, "bulk"))
    gr.title("Supply LEDs")
    for net, r, a, k_ in (("+15V", "10k", "LED_P15", "GND"), ("+5V", "2.2k", "LED_P5", "GND"), ("GND", "10k", "LED_N15", "-15V")):
        if net == "GND":
            gr.R(r, "LED_N15A", "GND", "-15 V LED current")
            d = refs("D"); p = s.add("Device:LED", d, "green", gr.x, gr.y, footprint="LED_SMD:LED_0805_2012Metric")
            s.label(p, "2", "LED_N15A"); s.power(p, "1", "-15V")
        else:
            gr.R(r, net, a, f"{net} LED current")
            d = refs("D"); p = s.add("Device:LED", d, "green", gr.x, gr.y, footprint="LED_SMD:LED_0805_2012Metric")
            s.label(p, "2", a); s.power(p, "1", "GND")
        gr.gap(); BOM.append((d, "LED green", "LED_SMD:LED_0805_2012Metric", "supply indicator"))

    s.text("RIBBONS", 20, 140, 2.2, True)
    s.text("To the master board (2 x 10): bus out, reply line in, +5 V to the master", 20, 150, 1.6)
    j = refs("J")
    m = {k: {"SCK": "BUS_SCK", "MOSI": "BUS_MOSI"}.get(v, v) for k, v in pinmaps.MASTER_RIBBON.items()}
    ic(s, refs, "Connector_Generic:Conn_02x10_Odd_Even", "MASTER", 60, 185, m, "Connector_IDC:IDC-Header_2x10_P2.54mm_Vertical",
       "ribbon to the master board", glob={"BUS_SCK", "BUS_MOSI", "REPLY"} | {f"CSO{i}" for i in range(8)}, ref=j)
    s.text("To the output board (2 x 8): the four part buses, noise in, +-15 V to the output board", 160, 150, 1.6)
    j = refs("J")
    ic(s, refs, "Connector_Generic:Conn_02x08_Odd_Even", "OUTPUT", 200, 185, dict(pinmaps.OUTPUT_RIBBON),
       "Connector_IDC:IDC-Header_2x08_P2.54mm_Vertical", "ribbon to the output board",
       glob={"UPPER_L", "UPPER_R", "LOWER_L", "LOWER_R", "NOISE"}, ref=j)
    return s

def main():
    root_uuid = kigen.uid("backplane-root")
    sheets = [("Slots", slots_sheet()), ("Power and ribbons", power_sheet())]
    root = kigen.Sheet(src, "Saturn 16 backplane", f"{PROJECT}.kicad_sch", paper="A4", project=PROJECT, comments=MC)
    root.text("SATURN 16 BACKPLANE", 20, 25, 4, True)
    notes = ["Eight voice-card slots and a service slot (DIN 41612 type C), the rack power entry",
             "with resettable fuses, and the ribbons to the master board and the output board.",
             "Bus, reply line, noise and the four part buses run to every slot.",
             "", "Status: rev A, provisional. See hardware/backplane/DESIGN.md."]
    for i, n in enumerate(notes): root.text(n, 20, 38 + i * 6, 2.0)
    sym = []
    for i, (name, sh) in enumerate(sheets):
        su = kigen.uid("backplane-sheet", sh.filename)
        sym.append((name, sh.filename, 20 + i * 90, 90, 80, 30, su, str(i + 2)))
    with open(os.path.join(OUT, f"{PROJECT}.kicad_sch"), "w") as fh:
        fh.write(root.render(root_uuid, None, "1", sym))
    report = []
    for (name, sh), (_, fn, *_r, su, pg) in zip(sheets, sym):
        with open(os.path.join(OUT, fn), "w") as fh: fh.write(sh.render(root_uuid, su, pg))
        un = sh.unconnected()
        if un: report.append(f"{fn}: unconnected pins {un}")
    json.dump({"meta": {"filename": f"{PROJECT}.kicad_pro", "version": 1}}, open(os.path.join(OUT, f"{PROJECT}.kicad_pro"), "w"), indent=2)
    open(os.path.join(OUT, "sym-lib-table"), "w").write('(sym_lib_table\n  (lib (name "Saturn16")(type "KiCad")(uri "${KIPRJMOD}/Saturn16.kicad_sym")(options "")(descr "Saturn 16 parts"))\n)\n')
    with open(os.path.join(OUT, "bom.csv"), "w", newline="") as fh:
        w = csv.writer(fh); w.writerow(["Reference", "Value", "Footprint", "Note"])
        for row in sorted(BOM, key=lambda r: (r[0].rstrip("0123456789"), int("".join(ch for ch in r[0] if ch.isdigit()) or 0))):
            w.writerow(row)
    open(os.path.join(OUT, "flagged-nets.txt"), "w").write("\n".join(sorted(set(FLAGS))) + "\n")
    print("\n".join(report) if report else "all pins connected or marked")
    print(f"{len(BOM)} BOM lines")

main()
