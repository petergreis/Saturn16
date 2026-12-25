"""Generates the Saturn 16 output board KiCad project.

Run:  python3 build.py <output folder>      (the repository keeps its output in ../kicad)
Sheets: audio (part buses to the six outputs); noise source and power.
Design notes: hardware/output-board/DESIGN.md.
"""
import json, os, sys, csv
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common"))
import kigen
from layout import BOM, FLAGS, Refs, Grid, ic, decouple, R0805, C0805, C1206, TRIM

OUT = sys.argv[1] if len(sys.argv) > 1 else "kicad"
PROJECT = "saturn16_output"
MC = ("Output board: part buses to six outputs, noise source", "Provisional (rev A): see hardware/output-board/DESIGN.md")
SO8 = "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm"
JACK = "Connector_Audio:Jack_6.35mm_Neutrik_NMJ6HCD2_Horizontal"
NPCAP = "Capacitor_THT:C_Radial_D6.3mm_H11.0mm_P2.50mm"
IDC16 = "Connector_IDC:IDC-Header_2x08_P2.54mm_Vertical"

os.makedirs(OUT, exist_ok=True)
# Standard symbols used here, kept in the project library so the schematic always matches it
std = kigen.SymbolSource()
extra = []
for lid, name in {"Amplifier_Operational:NE5532": "NE5532", "Transistor_BJT:2N3904": "2N3904",
                  "Device:R_Potentiometer_Trim": "R_Potentiometer_Trim", "Connector_Audio:AudioJack3": "AudioJack3"}.items():
    t, _ = std.tree(lid); t[1] = ("str", name); extra.append("  " + kigen.symlib.dump(t))
with open(os.path.join(OUT, "Saturn16.kicad_sym"), "w") as fh:
    fh.write("(kicad_symbol_lib (version 20220914) (generator saturn16_mklib)\n" + "\n".join(extra) + "\n)\n")
src = kigen.SymbolSource(os.path.join(OUT, "Saturn16.kicad_sym"))
OPAMP = "Saturn16:NE5532"

class OpAmps:
    """Hands out NE5532 sections (2 per package) and places each package's power unit."""
    def __init__(self, sheet, refs):
        self.s, self.refs, self.pkgs, self.free = sheet, refs, [], 0
    def next(self):
        if self.free == 0:
            self.pkgs.append(self.refs("U")); self.free = 2
        unit = 3 - self.free; self.free -= 1
        return self.pkgs[-1], unit
    def section(self, x, y, plus, minus, out, note=""):
        ref, unit = self.next()
        pins = {1: ("3", "2", "1"), 2: ("5", "6", "7")}[unit]
        ic(self.s, self.refs, OPAMP, "NE5532", x, y, {pins[0]: plus, pins[1]: minus, pins[2]: out}, SO8,
           note or "low-noise dual op-amp", ref=ref, unit=unit)
    def power_units(self, x, y, dx=30):
        for i, ref in enumerate(self.pkgs):
            ic(self.s, self.refs, OPAMP, "NE5532", x + i * dx, y, {"8": "+15V", "4": "-15V"}, SO8, "", ref=ref, unit=3)

# =============================================================================== audio
def audio_sheet():
    s = kigen.Sheet(src, "Saturn 16 output board - audio", "audio.kicad_sch", paper="A2", project=PROJECT, comments=MC)
    refs = Refs(0)
    ops = OpAmps(s, refs)
    s.text("PART BUSES TO SIX BALANCED OUTPUTS", 20, 20, 3.0, True)
    s.text("The voice cards' output VCAs drive currents onto four buses. Each bus ends here in a virtual ground.", 20, 28, 1.6)
    s.text("One voice at full level and 0 dB volume: +-50 uA -> +-1 V peak (the cards run their output VCAs 6 dB down).", 20, 33, 1.6)

    # current-to-voltage converters
    s.text("BUS INPUTS: current to voltage (20k: +6 dB back; 100 R + 330 pF: stable with up to 2 nF of bus capacitance)", 20, 48, 2.0, True)
    buses = ["UPPER_L", "UPPER_R", "LOWER_L", "LOWER_R"]
    for i, b in enumerate(buses):
        x = 40 + i * 95
        ops.section(x, 75, "GND", f"{b}_SJ", f"{b}_V", "bus current to voltage")
        gr = Grid(s, refs, x + 45, 60)
        gr.R("100", b, f"{b}_SJ", "isolates the bus capacitance", glob={b})
        gr.R("20k 1%", f"{b}_V", f"{b}_SJ", "")
        gr.C("330p C0G", f"{b}_V", f"{b}_SJ", "")
    s.text("Polarity: the converters invert; every output stage inverts once more, so all outputs are in phase.", 20, 100, 1.5)

    # output stages
    s.text("OUTPUT STAGES", 20, 118, 2.0, True)
    outs = [("MIX_L", ["UPPER_L_V", "LOWER_L_V"]), ("MIX_R", ["UPPER_R_V", "LOWER_R_V"]),
            ("UP_L", ["UPPER_L_V"]), ("UP_R", ["UPPER_R_V"]), ("LO_L", ["LOWER_L_V"]), ("LO_R", ["LOWER_R_V"])]
    names = {"MIX_L": "MIX L", "MIX_R": "MIX R", "UP_L": "UPPER L", "UP_R": "UPPER R", "LO_L": "LOWER L", "LO_R": "LOWER R"}
    for i, (o, ins) in enumerate(outs):
        col, row = i % 3, i // 3
        x, y = 40 + col * 125, 150 + row * 120
        s.text(f"{names[o]} output" + ("  (sum of both parts)" if o.startswith("MIX") else ""), x - 20, y - 20, 1.8, True)
        ops.section(x, y, "GND", f"{o}_SJ", f"{o}_OP")
        gr = Grid(s, refs, x + 50, y - 15)
        for n in ins:
            gr.R("10k 1%", n, f"{o}_SJ", "")
        gr.R("10k 1%", f"{o}_OP", f"{o}_SJ", "unity gain")
        gr.C("22u NP", f"{o}_OP", f"{o}_AC", "keeps DC off the jack", fp=NPCAP)
        gr.R("100k", f"{o}_AC", "GND", "bleeds the coupling cap: no plug-in thump")
        gr.R("100", f"{o}_AC", f"{o}_T", "build-out: drives cables, survives shorts")
        gr.R("100", f"{o}_R", "GND", "impedance-balanced: ring matches tip")
        j = refs("J")
        p = s.add("Saturn16:AudioJack3", j, names[o], x + 10, y + 45, footprint=JACK)
        s.label(p, "T", f"{o}_T"); s.label(p, "R", f"{o}_R"); s.power(p, "S", "GND")
        BOM.append((j, f"{names[o]} 6.35 mm TRS", JACK, "impedance-balanced line output"))
    s.text("OP-AMP SUPPLIES AND DECOUPLING", 420, 118, 2.0, True)
    ops.power_units(430, 150)
    gr = Grid(s, refs, 440, 185)
    decouple(gr, ["+15V", "-15V"] * len(ops.pkgs))
    return s

# =============================================================================== noise + power
def noise_sheet():
    s = kigen.Sheet(src, "Saturn 16 output board - noise and power", "noise.kicad_sch", paper="A3", project=PROJECT, comments=MC)
    refs = Refs(100)
    ops = OpAmps(s, refs)
    s.text("NOISE SOURCE  (for VCO-2's noise waveform on every voice)", 20, 20, 2.5, True)
    s.text("A reverse-biased base-emitter junction (avalanche, about 7-9 V) makes white noise; two stages raise it to about 10 Vpp.", 20, 28, 1.5)
    q = refs("Q")
    p = s.add("Saturn16:2N3904", q, "2N3904", 40, 60, footprint="Package_TO_SOT_THT:TO-92_Inline")
    s.label(p, "1", "NZ_E"); s.power(p, "2", "GND"); s.nc(p, "3")
    BOM.append((q, "2N3904", "Package_TO_SOT_THT:TO-92_Inline", "noise diode: emitter-base junction in breakdown; select for level"))
    gr = Grid(s, refs, 80, 45)
    gr.title("Bias and first stage (gain 48)")
    gr.R("100k", "+15V", "NZ_E", "about 70 uA through the junction")
    gr.C("1u", "NZ_E", "NZ_AC", "")
    gr.R("100k", "NZ_AC", "GND", "")
    gr.R("47k", "NZ1", "NZ1_FB", "")
    gr.R("1k", "NZ1_FB", "NZ1_G", "")
    gr.C("10u", "NZ1_G", "GND", "AC gain only: no DC offset", fp=C1206)
    ops.section(150, 70, "NZ_AC", "NZ1_FB", "NZ1", "noise amplifier")
    gr = Grid(s, refs, 210, 45)
    gr.title("Second stage (gain 2 to 12, set the level)")
    gr.C("1u", "NZ1", "NZ2_IN", "")
    gr.R("100k", "NZ2_IN", "GND", "")
    gr.R("4.7k", "NZ_OUT", "NZ2_T", "")
    gr.trim("50k", "NZ2_T", "NZ2_FB", "noise level: about 10 Vpp at NOISE")
    gr.R("4.7k", "NZ2_FB", "GND", "")
    gr.C("100p", "NZ_OUT", "NZ2_FB", "rolls off above about 30 kHz")
    gr.R("100", "NZ_OUT", "NOISE", "to the backplane", glob={"NOISE"})
    ops.section(150, 120, "NZ2_IN", "NZ2_FB", "NZ_OUT")
    ops.power_units(150, 165)
    gr = Grid(s, refs, 210, 160)
    decouple(gr, ["+15V", "-15V"])

    s.text("CONNECTION TO THE BACKPLANE  (2 x 8 ribbon; a ground between every bus)", 20, 200, 2.0, True)
    j = refs("J")
    m = {"1": "GND", "2": "UPPER_L", "3": "GND", "4": "UPPER_R", "5": "GND", "6": "LOWER_L", "7": "GND", "8": "LOWER_R",
         "9": "GND", "10": "NOISE", "11": "GND", "12": "GND", "13": "+15V", "14": "-15V", "15": "+15V", "16": "-15V"}
    ic(s, refs, "Connector_Generic:Conn_02x08_Odd_Even", "BACKPLANE", 60, 235, m, IDC16,
       "ribbon from the backplane: four part buses, noise, +-15 V", glob={"UPPER_L", "UPPER_R", "LOWER_L", "LOWER_R", "NOISE"}, ref=j)
    for i, net in enumerate(["+15V", "-15V", "GND"]):
        f = s.add("power:PWR_FLAG", f"#FLG0{i+1}", "PWR_FLAG", 130 + i * 15, 225); s.power(f, "1", net); FLAGS.append(net)
    gr = Grid(s, refs, 200, 222)
    gr.title("Bulk decoupling")
    gr.C("22u 25V", "+15V", "GND", "", fp="Capacitor_SMD:C_1210_3225Metric")
    gr.C("22u 25V", "GND", "-15V", "", fp="Capacitor_SMD:C_1210_3225Metric")
    return s

# =============================================================================== project
def main():
    root_uuid = kigen.uid("output-root")
    sheets = [("Audio", audio_sheet()), ("Noise and power", noise_sheet())]
    root = kigen.Sheet(src, "Saturn 16 output board", f"{PROJECT}.kicad_sch", paper="A4", project=PROJECT, comments=MC)
    root.text("SATURN 16 OUTPUT BOARD", 20, 25, 4, True)
    notes = ["Sums the four part buses (Upper L/R, Lower L/R) from the voice cards into six",
             "impedance-balanced 6.35 mm outputs: Mix L/R, Upper L/R, Lower L/R.",
             "Also makes the shared noise source for every voice's VCO-2.",
             "", "Status: rev A, provisional. See hardware/output-board/DESIGN.md."]
    for i, n in enumerate(notes): root.text(n, 20, 38 + i * 6, 2.0)
    sym = []
    for i, (name, sh) in enumerate(sheets):
        su = kigen.uid("output-sheet", sh.filename)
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
