"""Generates the Saturn 16 master board KiCad project.

Run:  python3 build.py <output folder>      (the repository keeps its output in ../kicad)
Sheets: Teensy 4.1 and power; MIDI; voice bus to the backplane and the front-panel connector.
Design notes: hardware/master-board/DESIGN.md. Pins match firmware/master_teensy/src/board.h.
"""
import json, os, sys, csv
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common"))
import kigen, layout
from layout import BOM, FLAGS, Refs, Grid, ic, decouple, R0805, C0805, C1206
from symgen import symbol

OUT = sys.argv[1] if len(sys.argv) > 1 else "kicad"
PROJECT = "saturn16_master"
MC = ("Master board: Teensy 4.1, MIDI, voice bus", "Provisional (rev A): see hardware/master-board/DESIGN.md")
SOT23 = "Package_TO_SOT_SMD:SOT-23"
HDR3 = "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical"
IDC20 = "Connector_IDC:IDC-Header_2x10_P2.54mm_Vertical"

# ------------------------------------------------------------------------- project library
B, W, PO, P, I = "bidirectional", "power_in", "power_out", "passive", "input"
# Teensy 4.1 outer pins, numbered like a DIP: 1-24 down the left (USB end at the top),
# 25-48 up the right. Pin names are the Teensy's own.
left = [("1", "GND", W)] + [(str(2 + i), str(i), B) for i in range(13)] + [("15", "3V3", P)] + \
       [(str(16 + i), str(24 + i), B) for i in range(9)]
right_top_down = [("48", "VIN", W), ("47", "GND", W), ("46", "3V3", PO)] + \
                 [(str(45 - i), str(23 - i), B) for i in range(11)] + [("34", "GND", W)] + \
                 [(str(33 - i), str(41 - i), B) for i in range(9)]
TEENSY = symbol("Teensy41", "A", "Teensy 4.1", "Saturn16:Teensy41_Socketed", "https://www.pjrc.com/store/teensy41.html",
                "PJRC Teensy 4.1 (i.MX RT1062, 600 MHz) on two 1x24 sockets; outer pins only", left, right_top_down, width=17.78)

def write_lib(folder):
    std = kigen.SymbolSource()
    # standard symbols kept in the project library so the schematic always matches it
    extra = []
    for lid, name in {"Isolator:H11L1": "H11L1", "74xGxx:74LVC2G125": "74LVC2G125", "74xx:74AHC244": "74AHC244"}.items():
        t, _ = std.tree(lid); t[1] = ("str", name); extra.append("  " + kigen.symlib.dump(t))
    with open(os.path.join(folder, "Saturn16.kicad_sym"), "w") as fh:
        fh.write("(kicad_symbol_lib (version 20220914) (generator saturn16_mklib)\n" + TEENSY + "\n" + "\n".join(extra) + "\n)\n")
    fp = os.path.join(folder, "Saturn16.pretty"); os.makedirs(fp, exist_ok=True)
    pads = [(str(i + 1), -7.62, -29.21 + 2.54 * i) for i in range(24)] + [(str(25 + i), 7.62, 29.21 - 2.54 * i) for i in range(24)]
    lines = ['(footprint "Teensy41_Socketed" (version 20221018) (generator saturn16_mklib) (layer "F.Cu")',
             '  (descr "PJRC Teensy 4.1 on two 1x24 2.54 mm sockets, rows 15.24 mm apart (outer pins only)")',
             '  (attr through_hole)',
             '  (fp_text reference "REF**" (at 0 -33) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))',
             '  (fp_text value "Teensy41_Socketed" (at 0 33) (layer "F.Fab") (effects (font (size 1 1) (thickness 0.15))))',
             '  (fp_rect (start -9 -31) (end 9 31) (stroke (width 0.12) (type solid)) (fill none) (layer "F.SilkS"))',
             '  (fp_rect (start -9 -31) (end 9 31) (stroke (width 0.05) (type solid)) (fill none) (layer "F.CrtYd"))',
             '  (fp_text user "USB" (at 0 -29) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))']
    for num, x, y in pads:
        lines.append(f'  (pad "{num}" thru_hole {"rect" if num == "1" else "circle"} (at {x} {y:.2f}) (size 1.7 1.7) (drill 1.0) (layers "*.Cu" "*.Mask"))')
    open(os.path.join(fp, "Teensy41_Socketed.kicad_mod"), "w").write("\n".join(lines + [")"]) + "\n")

os.makedirs(OUT, exist_ok=True)
write_lib(OUT)
src = kigen.SymbolSource(os.path.join(OUT, "Saturn16.kicad_sym"))

# =============================================================================== Teensy + power
def main_sheet():
    s = kigen.Sheet(src, "Saturn 16 master - Teensy 4.1 and power", "teensy.kicad_sch", paper="A3", project=PROJECT, comments=MC)
    refs = Refs(0)
    s.text("TEENSY 4.1 AND POWER", 20, 18, 2.5, True)
    m = {"1": "GND", "2": "MIDI_RX", "3": "MIDI_TX",                       # 0 RX1, 1 TX1
         "4": "CS0", "5": "CS1", "6": "CS2", "7": "CS3", "8": "CS4",        # 2-6
         "9": "REPLY_RX", "10": None,                                       # 7 RX2, 8 (TX2 unused)
         "11": "CS5", "12": "CS6", "13": "BUS_MOSI_T", "14": None,          # 9, 10, 11 MOSI, 12 MISO
         "15": "+3V3",
         "16": "PANEL_IO0", "17": "PANEL_IO1", "18": "PANEL_MOSI1", "19": "PANEL_SCK1", "20": "PANEL_IO2",  # 24-28
         "21": "PANEL_IO3", "22": "PANEL_IO4", "23": "PANEL_IO5", "24": "PANEL_IO6",                     # 29-32
         "48": "VIN", "47": "GND", "46": "+3V3",
         "45": None, "44": "TUNE", "43": None, "42": None, "41": "PANEL_SCL", "40": "PANEL_SDA",          # 23-18
         "39": None, "38": None, "37": None, "36": "CS7", "35": "BUS_SCK_T", "34": "GND",               # 17-13
         "33": None, "32": None, "31": "PANEL_MISO1", "30": "PANEL_CS1", "29": None, "28": None,          # 41-36
         "27": None, "26": None, "25": None}                                                             # 35-33
    # SPI1 for the panel display: 26 = MOSI1, 27 = SCK1, 38 = CS1, 39 = MISO1; I2C: 18 = SDA, 19 = SCL
    glob = {"MIDI_RX", "MIDI_TX", "REPLY_RX", "BUS_MOSI_T", "BUS_SCK_T", "TUNE", "VIN"} | {f"CS{i}" for i in range(8)} | \
           {n for n in m.values() if n and n.startswith("PANEL_")}
    ic(s, refs, "Saturn16:Teensy41", "Teensy 4.1", 80, 110, m, "Saturn16:Teensy41_Socketed",
       "master MCU; cut the VUSB-VIN pad on the Teensy (powered from the rack)", glob=glob, ref="A1")
    s.text("Teensy pin numbers next to the symbol pins are its own (0-41).", 50, 52, 1.4)
    s.text("USB device: the Teensy's micro USB (panel-mount extension to the rear panel).", 50, 175, 1.5)
    s.text("USB host: the Teensy's 5-pin host header with the PJRC USB host cable to a", 50, 181, 1.5)
    s.text("front-panel USB-A socket (keyboards and controllers, no computer needed).", 50, 187, 1.5)

    s.text("POWER  (+5 V from the backplane ribbon)", 170, 40, 2.0, True)
    d = refs("D")
    p = s.add("Device:D_Schottky", d, "SS14", 190, 60, footprint="Diode_SMD:D_SMA")
    s.power(p, "2", "+5V"); s.label(p, "1", "VIN", glob=True)
    BOM.append((d, "SS14", "Diode_SMD:D_SMA", "rack +5 V into VIN; USB can't feed back into the rack"))
    s.text("Cut the VUSB-VIN pad on the Teensy so USB and the rack supply stay separate.", 170, 72, 1.4)
    for i, net in enumerate(["+5V", "GND"]):
        f = s.add("power:PWR_FLAG", f"#FLG0{i+1}", "PWR_FLAG", 245 + i * 15, 52); s.power(f, "1", net); FLAGS.append(net)
    f = s.add("power:PWR_FLAG", "#FLG03", "PWR_FLAG", 275, 52); s.label(f, "1", "VIN", glob=True); FLAGS.append("VIN")
    gr = Grid(s, refs, 200, 85)
    gr.title("Decoupling")
    gr.C("10u", "+5V", "GND", "", fp=C1206)
    gr.C("10u", "+3V3", "GND", "", fp=C1206)
    gr.C("100n", "+3V3", "GND", "")
    gr.title("COMPU-TUNE button (also on the panel connector)")
    sw = refs("SW")
    p = s.add("Switch:SW_Push", sw, "TUNE", 210, 150, footprint="Button_Switch_THT:SW_PUSH_6mm")
    s.label(p, "1", "TUNE", glob=True); s.power(p, "2", "GND")
    BOM.append((sw, "SW_Push", "Button_Switch_THT:SW_PUSH_6mm", "starts autotune (the firmware uses an internal pull-up)"))
    return s

# =============================================================================== MIDI
def midi_sheet():
    s = kigen.Sheet(src, "Saturn 16 master - MIDI", "midi.kicad_sch", paper="A3", project=PROJECT, comments=MC)
    refs = Refs(100)
    s.text("MIDI IN, OUT, THRU  (MIDI 1.0, 3.3 V electrical specification)", 20, 18, 2.5, True)
    s.text("Panel-mount 5-pin DIN sockets, wired to the 3-pin headers: header 1 = DIN pin 4, 2 = DIN pin 5, 3 = DIN pin 2 (shield).", 20, 26, 1.5)

    # MIDI IN
    s.text("MIDI IN: optocoupler, the input is isolated from the rack ground", 20, 45, 1.8, True)
    j = refs("J")
    p = s.add("Connector_Generic:Conn_01x03", j, "MIDI IN", 40, 70, footprint=HDR3)
    s.label(p, "1", "IN_4"); s.label(p, "2", "IN_5"); s.nc(p, "3")
    BOM.append((j, "MIDI IN", HDR3, "to a panel DIN socket (shield not connected at the input)"))
    ic(s, refs, "Saturn16:H11L1", "H11L1", 130, 72, {"1": "IN_A", "2": "IN_5", "3": None, "4": "MIDI_RX", "5": "GND", "6": "+3V3"},
       "Package_DIP:DIP-6_W7.62mm", "Schmitt-trigger optocoupler, works from 3.3 V", glob={"MIDI_RX"})
    gr = Grid(s, refs, 80, 55)
    gr.R("220", "IN_4", "IN_A", "MIDI current limit")
    gr.D("IN_5", "IN_A", "reverse protection across the LED")
    gr.R("1k", "+3V3", "MIDI_RX", "output pull-up", glob={"MIDI_RX"})
    gr.C("100n", "+3V3", "GND", "decoupling")

    # OUT and THRU
    s.text("MIDI OUT and THRU: 74LVC2G125 drivers, 33 R to +3.3 V on pin 4, 10 R on pin 5", 20, 120, 1.8, True)
    u = refs("U")
    ic(s, refs, "Saturn16:74LVC2G125", "74LVC2G125", 90, 145, {"1": "GND", "2": "MIDI_TX", "6": "OUT_DRV"},
       "Package_SO:VSSOP-8_2.3x2mm_P0.5mm", "MIDI OUT / THRU drivers", glob={"MIDI_TX"}, ref=u, unit=1)
    ic(s, refs, "Saturn16:74LVC2G125", "74LVC2G125", 90, 175, {"7": "GND", "5": "MIDI_RX", "3": "THRU_DRV"},
       "Package_SO:VSSOP-8_2.3x2mm_P0.5mm", "", glob={"MIDI_RX"}, ref=u, unit=2)
    ic(s, refs, "Saturn16:74LVC2G125", "74LVC2G125", 90, 205, {"4": "GND", "8": "+3V3"},
       "Package_SO:VSSOP-8_2.3x2mm_P0.5mm", "", ref=u, unit=3)
    gr = Grid(s, refs, 160, 135)
    gr.title("MIDI OUT (from the Teensy's TX1)")
    gr.R("10", "OUT_DRV", "OUT_5", "")
    gr.R("33", "+3V3", "OUT_4", "")
    gr.title("MIDI THRU (hardware copy of MIDI IN)")
    gr.R("10", "THRU_DRV", "THRU_5", "")
    gr.R("33", "+3V3", "THRU_4", "")
    gr.C("100n", "+3V3", "GND", "decoupling")
    for name, n4, n5, y in (("MIDI OUT", "OUT_4", "OUT_5", 145), ("MIDI THRU", "THRU_4", "THRU_5", 185)):
        j = refs("J")
        p = s.add("Connector_Generic:Conn_01x03", j, name, 260, y, footprint=HDR3)
        s.label(p, "1", n4); s.label(p, "2", n5); s.power(p, "3", "GND")
        BOM.append((j, name, HDR3, "to a panel DIN socket; pin 3 = shield"))
    return s

# =============================================================================== bus and panel
def bus_sheet():
    s = kigen.Sheet(src, "Saturn 16 master - voice bus and panel", "bus.kicad_sch", paper="A3", project=PROJECT, comments=MC)
    refs = Refs(200)
    s.text("VOICE BUS TO THE BACKPLANE  (SPI mode 3, 8 MHz; one chip select per card)", 20, 18, 2.5, True)
    # pull-ups so no card is selected while the Teensy boots
    gr = Grid(s, refs, 40, 35)
    gr.title("Chip selects idle high")
    for i in range(8): gr.R("10k", "+3V3", f"CS{i}", "", glob={f"CS{i}"})
    gr.R("10k", "+3V3", "BUS_SCK_T", "SCK idles high (mode 3)", glob={"BUS_SCK_T"})
    # buffers
    u1, u2 = refs("U"), refs("U")
    m1 = {"1": "GND", "19": "GND", "2": "BUS_SCK_T", "4": "BUS_MOSI_T", "6": "CS0", "8": "CS1",
          "17": "CS2", "15": "CS3", "13": "CS4", "11": "CS5",
          "18": "SCK_B", "16": "MOSI_B", "14": "CS0_B", "12": "CS1_B", "3": "CS2_B", "5": "CS3_B", "7": "CS4_B", "9": "CS5_B",
          "20": "+3V3", "10": "GND"}
    m2 = {"1": "GND", "19": "GND", "2": "CS6", "4": "CS7", "6": "GND", "8": "GND", "17": "GND", "15": "GND", "13": "GND", "11": "GND",
          "18": "CS6_B", "16": "CS7_B", "14": None, "12": None, "3": None, "5": None, "7": None, "9": None, "20": "+3V3", "10": "GND"}
    g = {"BUS_SCK_T", "BUS_MOSI_T"} | {f"CS{i}" for i in range(8)}
    ic(s, refs, "Saturn16:74AHC244", "74AHC244", 140, 75, m1, "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm", "backplane drivers", glob=g, ref=u1)
    ic(s, refs, "Saturn16:74AHC244", "74AHC244", 140, 145, m2, "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm", "backplane drivers", glob=g, ref=u2)
    gr = Grid(s, refs, 200, 35)
    gr.title("Series termination (long backplane lines)")
    for a, b in [("SCK_B", "SCK"), ("MOSI_B", "MOSI")] + [(f"CS{i}_B", f"CSO{i}") for i in range(8)]:
        gr.R("33", a, b, "")
    gr.title("Reply line from the cards (open drain)")
    gr.R("1k", "+3V3", "REPLY", "pull-up for the shared line")
    gr.R("100", "REPLY", "REPLY_RX", "to RX2", glob={"REPLY_RX"})
    gr.title("Decoupling")
    gr.C("100n", "+3V3", "GND", ""); gr.C("100n", "+3V3", "GND", "")

    j = refs("J")
    m = {"1": "GND", "2": "SCK", "3": "GND", "4": "MOSI", "5": "GND", "6": "REPLY", "7": "CSO0", "8": "CSO1", "9": "CSO2", "10": "CSO3",
         "11": "CSO4", "12": "CSO5", "13": "CSO6", "14": "CSO7", "15": "GND", "16": "GND", "17": "+5V", "18": "+5V", "19": "GND", "20": "GND"}
    ic(s, refs, "Connector_Generic:Conn_02x10_Odd_Even", "BACKPLANE", 330, 80, m, IDC20,
       "ribbon to the backplane: bus, reply line, +5 V in", ref=j)

    s.text("FRONT PANEL CONNECTOR  (phase 3: display on SPI1, encoders and buttons on I2C / GPIO)", 20, 200, 2.0, True)
    j = refs("J")
    m = {"1": "+5V", "2": "+3V3", "3": "GND", "4": "GND", "5": "PANEL_SDA", "6": "PANEL_SCL", "7": "PANEL_MOSI1", "8": "PANEL_SCK1",
         "9": "PANEL_MISO1", "10": "PANEL_CS1", "11": "PANEL_IO0", "12": "PANEL_IO1", "13": "PANEL_IO2", "14": "PANEL_IO3",
         "15": "PANEL_IO4", "16": "PANEL_IO5", "17": "PANEL_IO6", "18": "TUNE", "19": "GND", "20": "GND"}
    ic(s, refs, "Connector_Generic:Conn_02x10_Odd_Even", "PANEL", 330, 230, m, IDC20, "ribbon to the front panel",
       glob={n for n in m.values() if n.startswith("PANEL_")} | {"TUNE"}, ref=j)
    gr = Grid(s, refs, 200, 215)
    gr.title("I2C pull-ups")
    gr.R("4.7k", "+3V3", "PANEL_SDA", "", glob={"PANEL_SDA"})
    gr.R("4.7k", "+3V3", "PANEL_SCL", "", glob={"PANEL_SCL"})
    return s

# =============================================================================== project
def main():
    root_uuid = kigen.uid("master-root")
    sheets = [("Teensy and power", main_sheet()), ("MIDI", midi_sheet()), ("Voice bus and panel", bus_sheet())]
    root = kigen.Sheet(src, "Saturn 16 master board", f"{PROJECT}.kicad_sch", paper="A4", project=PROJECT, comments=MC)
    root.text("SATURN 16 MASTER BOARD", 20, 25, 4, True)
    notes = ["Teensy 4.1: MIDI (DIN in/out/thru, USB device, USB host), patches on SD,",
             "voice assignment, LFOs, arpeggiator. Firmware: firmware/master_teensy, firmware/core.",
             "Drives the voice bus on the backplane and reads the cards' shared reply line.",
             "", "Status: rev A, provisional. See hardware/master-board/DESIGN.md."]
    for i, n in enumerate(notes): root.text(n, 20, 38 + i * 6, 2.0)
    sym = []
    for i, (name, sh) in enumerate(sheets):
        su = kigen.uid("master-sheet", sh.filename)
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
    open(os.path.join(OUT, "fp-lib-table"), "w").write('(fp_lib_table\n  (lib (name "Saturn16")(type "KiCad")(uri "${KIPRJMOD}/Saturn16.pretty")(options "")(descr "Saturn 16 footprints"))\n)\n')
    with open(os.path.join(OUT, "bom.csv"), "w", newline="") as fh:
        w = csv.writer(fh); w.writerow(["Reference", "Value", "Footprint", "Note"])
        for row in sorted(BOM, key=lambda r: (r[0].rstrip("0123456789"), int("".join(ch for ch in r[0] if ch.isdigit()) or 0))):
            w.writerow(row)
    open(os.path.join(OUT, "flagged-nets.txt"), "w").write("\n".join(sorted(set(FLAGS))) + "\n")
    print("\n".join(report) if report else "all pins connected or marked")
    print(f"{len(BOM)} BOM lines")

main()
