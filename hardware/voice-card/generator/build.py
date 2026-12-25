"""Generates the Saturn 16 voice card KiCad project.

Run:  python3 build.py <output folder>      (the repository keeps its output in ../kicad)
Sheets: power and backplane connector, control (Pico 2, DACs, shift registers), voice 0, voice 1.
Every value here is explained in hardware/voice-card/DESIGN.md. Needs KiCad's standard symbol
library (found automatically, or set KICAD7_SYMBOL_DIR).
"""
import json, os, sys, csv
import kigen, mklib

OUT = sys.argv[1] if len(sys.argv) > 1 else "proj"
PROJECT = "saturn16_voicecard"

R0805 = "Resistor_SMD:R_0805_2012Metric"
C0805 = "Capacitor_SMD:C_0805_2012Metric"
C1206 = "Capacitor_SMD:C_1206_3216Metric"
SO14 = "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm"
SO16 = "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm"
TRIM = "Potentiometer_THT:Potentiometer_Bourns_3296W_Vertical"
SOD123 = "Diode_SMD:D_SOD-123"
SOT23 = "Package_TO_SOT_SMD:SOT-23"
AXIAL = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal"

# Standard-library symbols whose KiCad 7 drawing differs from newer KiCad versions are kept in the
# project library too, so the schematic always matches its library (no "symbol mismatch" in ERC).
_std = kigen.SymbolSource()
COPIED = {"Audio:AS3340": "AS3340", "Device:R_Potentiometer_Trim": "R_Potentiometer_Trim",
          "Reference_Voltage:LM4040DBZ-10": "LM4040DBZ-10"}
extra = []
for lid, name in COPIED.items():
    t, _ = _std.tree(lid)
    t[1] = ("str", name)
    extra.append(kigen.symlib.dump(t))
mklib.EXTRA_SYMBOLS = extra
mklib.write_lib(os.path.join(OUT, "Saturn16.kicad_sym"))
mklib.write_pico_footprint(os.path.join(OUT, "Saturn16.pretty"))
src = kigen.SymbolSource(os.path.join(OUT, "Saturn16.kicad_sym"))

BOM = []   # (ref, value, footprint, note)
FLAGS = [] # nets with a PWR_FLAG (for ercheck.py)

class Refs:
    def __init__(self, base): self.n = {}; self.base = base
    def __call__(self, prefix):
        self.n[prefix] = self.n.get(prefix, 0) + 1
        return f"{prefix}{self.base + self.n[prefix]}"

class Grid:
    """Places horizontal 2-pin parts in rows: NET_A --[part]-- NET_B."""
    def __init__(self, sheet, refs, x, y, dy=7.62):
        self.s, self.refs, self.x, self.y, self.dy = sheet, refs, x, y, dy
    def _row(self):
        y = self.y; self.y += self.dy; return y
    def gap(self, n=1): self.y += self.dy * n
    def title(self, t):
        self.y += 2.54
        self.s.text(t, self.x - 22, self.y, 1.5, True); self.y += 3.81
    def two(self, kind, value, a, b, fp, note="", glob=()):
        y = self._row()
        lib = {"R": "Device:R", "C": "Device:C", "D": "Diode:1N4148W"}[kind]
        ref = self.refs(kind)
        p = self.s.add(lib, ref, value, self.x, y, rot=0 if kind == "D" else 90, footprint=fp)
        g = set(glob)
        for pin, net in (("1", a), ("2", b)):
            if net in kigen.Sheet.POWER: self.s.power(p, pin, net)
            else: self.s.label(p, pin, net, glob=net in g)
        BOM.append((ref, value, fp, note))
        return p
    def R(self, value, a, b, note="", fp=R0805, glob=()): return self.two("R", value, a, b, fp, note, glob)
    def C(self, value, a, b, note="", fp=C0805, glob=()): return self.two("C", value, a, b, fp, note, glob)
    def D(self, a, k, note=""):
        # 1N4148W: pin 1 = K, pin 2 = A
        return self.two("D", "1N4148W", k, a, SOD123, note)
    def trim(self, value, a, wiper_and_end, note=""):
        """Trimmer used as a variable resistor: pin 1 = a, pins 2 and 3 joined."""
        y = self._row() + 1.27
        ref = self.refs("RV")
        p = self.s.add("Saturn16:R_Potentiometer_Trim", ref, value, self.x, y, rot=90, footprint=TRIM)
        for pin, net in (("1", a), ("3", wiper_and_end)):
            if net in kigen.Sheet.POWER: self.s.power(p, pin, net)
            else: self.s.label(p, pin, net)
        # wiper joined to pin 3 with a short wire
        (wx, wy), _ = p.pin("2"); (ex, ey), (dx, dy) = p.pin("3")
        ex2 = ex + dx * 2.54
        for a_, b_ in (((wx, wy), (wx, wy - 1.27)), ((wx, wy - 1.27), (ex2, wy - 1.27)), ((ex2, wy - 1.27), (ex2, ey))):
            self.s.items.append(("wire", a_, b_))
        self.s.connected.add((p.ref, p.unit, "2"))
        self.y += 2.54
        BOM.append((ref, value, TRIM, note))


def ic(sheet, refs, lib_id, value, x, y, mapping, fp, note="", glob=(), unit=1, ref=None, rot=0):
    ref = ref or refs("U")
    p = sheet.add(lib_id, ref, value, x, y, rot=rot, unit=unit, footprint=fp)
    g = set(glob)
    for pin, net in mapping.items():
        if net is None: sheet.nc(p, pin)
        elif net in kigen.Sheet.POWER: sheet.power(p, pin, net)
        else: sheet.label(p, pin, net, glob=net in g)
    if unit == 1: BOM.append((ref, value, fp, note))
    return ref


def decouple(grid, nets, note="decoupling"):
    for n in nets: grid.C("100n", n, "GND", note)

# =============================================================================== voice
def voice_sheet(v):
    s = kigen.Sheet(src, f"Saturn 16 voice card - voice {v}", f"voice{v}.kicad_sch", paper="A1", project=PROJECT)
    refs = Refs(100 * (v + 1))
    G = lambda n: f"V{v}_{n}"
    globs = set()
    def gl(n): globs.add(n); return n
    s.text(f"VOICE {v}  (card voice {v}; DAC chip {v} channels 0-7, chip 2 channels {4*v}-{4*v+3}; shift register bits {12*v}-{12*v+11})", 30, 22, 3.0, True)
    s.box(25, 30, 815, 218); s.box(25, 224, 815, 420); s.box(25, 426, 815, 580)

    tl_a, tl_b = refs("U"), refs("U")       # two TL074 per voice
    # ------------------------------------------------------------------ band 1: oscillators
    for k in (1, 2):
        x0 = 45 + (k - 1) * 245
        n = f"VCO{k}_"
        s.text(f"VCO-{k}  (AS3340)", x0 - 15, 42, 2.5, True)
        m = {"16": "+15V", "12": "GND", "3": n + "VEE", "2": n + "S2", "1": n + "S1",
             "14": n + "RS", "15": n + "FCI", "13": n + "LFI", "11": n + "CAP", "9": n + "SSI",
             "7": None, "5": n + "PW", "4": n + "PULSE", "8": n + "SAWRAW", "10": n + "TRIRAW",
             "6": None if k == 1 else "VCO2_SYNC_IN"}
        ic(s, refs, "Saturn16:AS3340", "AS3340", x0 + 10, 72, m, SO16, f"VCO-{k}")
        gr = Grid(s, refs, x0 + 85, 42)
        gr.title("Supply and temperature compensation")
        gr.R("820", n + "VEE", "-15V", "VEE from -15 V; the on-chip 7.4 V zener sets about -6.5 V")
        fl = s.add("power:PWR_FLAG", f"#FLG{v}{k}", "PWR_FLAG", x0 + 40, 140)
        s.label(fl, "1", n + "VEE"); FLAGS.append(n + "VEE")
        gr.R("5.6k 1%", n + "S2", n + "VEE", "RT: tempco reference current")
        gr.R("18k 1%", n + "S1", n + "S1T", "RZ fixed part")
        gr.trim("10k", n + "S1T", n + "VEE", "RZ trim: tempco null (Alfa tuning note)")
        gr.R("1.5k 0.1%", n + "RS", n + "RST", "RS: 1 V/oct scale at 100k")
        gr.trim("500", n + "RST", "GND", "RS trim (autotune absorbs the rest)")
        gr.title("Pitch CV: 0-5 V = 14 octaves")
        gr.R("1k", gl(G(f"PITCH{k}_CV")), n + "PF", "DAC smoothing", glob=globs)
        gr.C("100n", n + "PF", "GND", "DAC smoothing, 1.6 kHz")
        gr.R("34.8k 0.1%", n + "PF", n + "FCI", "with the 1k: 35.8k = 0.357 V/oct")
        gr.R("1.2M", "-10V", n + "FCI", "offset: code 0 = about 2 Hz")
        gr.R("470", n + "FCI", n + "FCC", "summing node stability")
        gr.C("10n", n + "FCC", "GND", "")
        gr.title("Reference current, timing, PWM")
        gr.R("1.5M", "+15V", n + "LFI", "reference current 10 uA")
        gr.R("470", n + "LFI", n + "LFC", "")
        gr.C("10n", n + "LFC", "GND", "")
        gr.C("1n C0G", n + "CAP", "GND", "timing capacitor, low tempco", fp=C1206)
        gr.C("1u", n + "SSI", "GND", "soft-sync pin: holds the 1/3 Vcc trip point")
        gr.R("1k", gl(G(f"PW{k}_CV")), n + "PW", "0-5 V = 0-100 % duty", glob=globs)
        gr.C("10n", n + "PW", "GND", "")
        gr = Grid(s, refs, x0 + 165, 42)
        gr.title("Outputs")
        gr.R("47k", n + "PULSE", "GND", "pulse output is an open emitter")
        gr.R("47k", n + "PULSE", gl(G(f"VCO{k}_EDGE")), "to the RP2350 period counter", glob=globs)
        gr.C("1u", n + "PULSE", n + "PUL_AC", "")
        gr.R("37.4k", n + "PUL_AC", n + "PUL", "13.7 V pulse -> 10 Vpp")
        gr.R("100k", n + "PUL", "GND", "")
        gr.C("1u", n + "SAWRAW", n + "SAW", "0-10 V saw, AC coupled")
        gr.R("100k", n + "SAW", "GND", "")
        gr.C("1u", n + "TRIRAW", n + "TRI_AC", "0-5 V triangle, AC coupled")
        gr.R("100k", n + "TRI_AC", "GND", "")
        decouple(gr, ["+15V"])
        cl = refs("D")
        p = s.add("Diode:BAT54S", cl, "BAT54S", x0 + 10, 122, footprint=SOT23)
        s.power(p, "1", "GND"); s.power(p, "2", "+3V3"); s.label(p, "3", G(f"VCO{k}_EDGE"), glob=True)
        BOM.append((cl, "BAT54S", SOT23, "clamps the counter input to 0..3.3 V"))
        s.text("Counter input clamp", x0, 112, 1.5)

    x0 = 545
    s.text("WAVE SHAPING  (all waves about 10 Vpp, centred on 0 V)", x0 - 15, 42, 2.5, True)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", x0, 70, {"3": "VCO1_TRI_AC", "2": "VCO1_TRI_FB", "1": "VCO1_TRI"}, SO14, "triangle x2, sine, mixer, HPF integrator", ref=tl_a, unit=1)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", x0, 120, {"5": "VCO2_SHAPE", "6": "VCO2_SINE_FB", "7": "VCO2_SINE"}, SO14, "", ref=tl_a, unit=2)
    gr = Grid(s, refs, x0 + 70, 42)
    gr.title("VCO-1 triangle x2")
    gr.R("10k", "VCO1_TRI", "VCO1_TRI_FB", "")
    gr.R("10k", "VCO1_TRI_FB", "GND", "")
    gr.title("VCO-2 sine: diode shaper on the triangle, then x4")
    gr.R("10k", "VCO2_TRI_AC", "VCO2_SHAPE", "")
    gr.D("VCO2_SHAPE", "VCO2_DM1", "soft clip +")
    gr.D("VCO2_DM1", "GND", "")
    gr.D("GND", "VCO2_DM2", "soft clip -")
    gr.D("VCO2_DM2", "VCO2_SHAPE", "")
    gr.R("30k", "VCO2_SINE", "VCO2_SINE_FB", "gain 4")
    gr.R("10k", "VCO2_SINE_FB", "GND", "")
    gr.title("Noise from the backplane")
    gr.C("1u", gl("NOISE"), "NOISE_AC", "", glob=globs)
    gr.R("100k", "NOISE_AC", "GND", "")
    gr.title("Hard sync: VCO-1 saw edge -> VCO-2")
    gr.C("1n", "VCO1_SAWRAW", "SYNC_C", "falling saw edge -> negative spike")

    x0 = 700
    s.text("WAVE SELECT  (A1 A0: 00 = S1 ... 11 = S4)", x0 - 15, 42, 2.5, True)
    for k, srcs in ((1, ["VCO1_TRI", "VCO1_SAW", "VCO1_PUL", "VCO1_PUL"]),
                    (2, ["VCO2_SINE", "VCO2_SAW", "VCO2_PUL", "NOISE_AC"])):
        m = {"4": srcs[0], "5": srcs[1], "6": srcs[2], "7": srcs[3], "8": f"VCO{k}_OUT",
             "1": gl(G(f"VCO{k}_A0")), "16": gl(G(f"VCO{k}_A1")), "2": "+5V", "15": "GND", "14": "+15V", "3": "-15V",
             "13": "GND", "12": "GND", "11": "GND", "10": "GND", "9": "GND"}
        ic(s, refs, "Saturn16:DG409", "DG409", x0 + 20, 75 + (k - 1) * 60, m, SO16, f"VCO-{k} wave select", glob=globs)
    gr = Grid(s, refs, x0 + 90, 160)
    gr.title("Mux decoupling")
    decouple(gr, ["+15V", "-15V", "+15V", "-15V"])

    # ------------------------------------------------------------------ band 2: VCAs, mixer, HPF, VCF
    y0 = 224
    s.text("VCA 1: LEVELS, CROSS MOD, RESONANCE  (AS2164, -33 mV/dB, 0 V = unity)", 35, y0 + 12, 2.5, True)
    ic(s, refs, "Saturn16:AS2164", "AS2164", 55, y0 + 45,
       {"2": "L1_IIN", "3": "LEVEL1_VC", "4": "MIX_SJ", "7": "L2_IIN", "6": "LEVEL2_VC", "5": "MIX_SJ",
        "10": "XM_IIN", "11": "XMOD_VC", "12": "VCO1_FCI", "15": "RES_IIN", "14": "RES_VC", "13": "VCF_IN1",
        "1": None, "8": "GND", "16": "+15V", "9": "-15V"}, SO16, "levels / cross mod / resonance")
    gr = Grid(s, refs, 130, y0 + 15)
    gr.title("Signal inputs (current in, ~0 V)")
    gr.R("30k", "VCO1_OUT", "L1_IIN", "VCO-1 level")
    gr.R("30k", "VCO2_OUT", "L2_IIN", "VCO-2 level")
    gr.R("165k", "VCO2_OUT", "XM_IIN", "cross mod: +-5 V -> +-30 uA = +-3 oct at unity")
    gr.R("15k", "RES_INV", "RES_IIN", "resonance: k = 68k/15k = 4.5 at unity")
    decouple(gr, ["+15V", "-15V"])
    gr = Grid(s, refs, 210, y0 + 15)
    gr.title("CVs: 0-5 V DAC -> 0-3.33 V = 0-100 dB")
    for nm, cv in (("LEVEL1", "LEVEL1_CV"), ("LEVEL2", "LEVEL2_CV"), ("XMOD", "XMOD_CV"), ("RES", "RES_CV")):
        gr.R("1k", gl(G(cv)), nm + "_VC", "", glob=globs)
        gr.R("2.49k", nm + "_VC", "GND", "with the VC pin's 10k: ratio 0.666")
        gr.C("100n", nm + "_VC", "GND", "")

    x0 = 290
    s.text("MIXER", x0 - 15, y0 + 12, 2.5, True)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", x0, y0 + 40, {"9": "MIX_SJ", "10": "GND", "8": "MIX"}, SO14, "", ref=tl_a, unit=3)
    gr = Grid(s, refs, x0 + 10, y0 + 65)
    gr.title("Current to voltage")
    gr.R("30k", "MIX", "MIX_SJ", "")
    gr.C("100p", "MIX", "MIX_SJ", "")

    x0 = 395
    s.text("HPF  (VCA integrator: f = g / (2 pi 30k 1n), 5.3 kHz at unity)", x0 - 15, y0 + 12, 2.5, True)
    ic(s, refs, "Saturn16:AS2164", "AS2164", x0 + 25, y0 + 45,
       {"2": "HPF_VIN", "3": "HPF_VC", "4": "HPF_ISJ", "7": "VCAL_IIN", "6": "VCAL_VC", "5": "OUTL_I",
        "10": "VCAR_IIN", "11": "VCAR_VC", "12": "OUTR_I", "15": "GND", "14": "GND", "13": "GND",
        "1": None, "8": "GND", "16": "+15V", "9": "-15V"}, SO16, "HPF / output VCAs L, R")
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", x0 - 85, y0 + 110, {"13": "HPF_ISJ", "12": "GND", "14": "HPF_X"}, SO14, "", ref=tl_a, unit=4)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", x0 - 85, y0 + 140, {"2": "HPF_OSJ", "3": "GND", "1": "HPF_OUT"}, SO14, "HPF summer, resonance inverter, HPF CV, VCF CV", ref=tl_b, unit=1)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", x0 - 85, y0 + 170, {"9": "HPFC_SJ", "10": "GND", "8": "HPF_VC"}, SO14, "", ref=tl_b, unit=3)
    gr = Grid(s, refs, x0 + 105, y0 + 15)
    gr.title("Integrator (low-pass of -input)")
    gr.R("30k", "MIX", "HPF_VIN", "")
    gr.R("30k", "HPF_X", "HPF_VIN", "")
    gr.C("1n C0G", "HPF_X", "HPF_ISJ", "", fp=C1206)
    gr.title("Output = -(in - low-pass)")
    gr.R("30k", "MIX", "HPF_OSJ", "")
    gr.R("30k", "HPF_X", "HPF_OSJ", "")
    gr.R("30k", "HPF_OUT", "HPF_OSJ", "")
    gr.title("Cutoff CV: Vc = 1.60 V - 0.437 x Vdac")
    gr.R("100k 0.1%", gl(G("HPF_CV")), "HPFC_SJ", "", glob=globs)
    gr.R("274k 0.1%", "-10V", "HPFC_SJ", "")
    gr.R("43.7k 0.1%", "HPF_VC", "HPFC_SJ", "")
    decouple(gr, ["+15V", "-15V"])

    x0 = 600
    s.text("VCF  (AS3109; stage R 68k, C 240p: 250 Hz at VC = 0; -19 mV/oct)", x0 - 15, y0 + 12, 2.5, True)
    ic(s, refs, "Saturn16:AS3109", "AS3109", x0 + 20, y0 + 45,
       {"2": "VCF_IN1", "3": "VCF_C1", "4": "VCF_OUT1", "5": "VCF_IN2", "6": "VCF_C2", "7": "VCF_OUT2", "9": "VCF_VC", "1": "GND",
        "10": "VCF_IN3", "11": "VCF_C3", "12": "VCF_OUT3", "13": "VCF_IN4", "14": "VCF_C4", "15": "VCF_OUT4", "16": "+15V", "8": "-15V"},
       SO16, "4-pole low-pass filter")
    gr = Grid(s, refs, x0 + 110, y0 + 15)
    gr.title("Stages: R from the previous and from its own output")
    gr.R("100k", "HPF_OUT", "VCF_IN1", "input level (sets the drive)")
    for i in range(1, 5):
        if i > 1: gr.R("68k 1%", f"VCF_OUT{i-1}", f"VCF_IN{i}", "")
        gr.R("68k 1%", f"VCF_OUT{i}", f"VCF_IN{i}", "")
        gr.C("240p C0G", f"VCF_C{i}", "GND", "")
    decouple(gr, ["+15V", "-15V"])

    x0 = 470; y0 = 426
    s.text("RESONANCE AND CUTOFF CV", x0 - 15, y0 + 12, 2.5, True)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", x0, y0 + 40, {"6": "RES_SJ", "5": "GND", "7": "RES_INV"}, SO14, "", ref=tl_b, unit=2)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", x0, y0 + 95, {"13": "VCFC_SJ", "12": "GND", "14": "VCFC_OUT"}, SO14, "", ref=tl_b, unit=4)
    gr = Grid(s, refs, x0 + 70, y0 + 15)
    gr.title("Resonance: inverted stage 4 back to stage 1")
    gr.R("10k", "VCF_OUT4", "RES_SJ", "")
    gr.R("10k", "RES_INV", "RES_SJ", "")
    gr.title("Cutoff CV: -19 mV/oct, 0 V at 250 Hz")
    gr.R("75k 0.1%", gl(G("VCF_CV")), "VCFC_SJ", "-0.606 V/oct", glob=globs)
    gr.R("453k 0.1%", "-10V", "VCFC_SJ", "offset: 0 V at 3.64 oct (250 Hz)")
    gr.R("100k 0.1%", "VCFC_OUT", "VCFC_SJ", "")
    gr.R("16.9k 1%", "VCFC_OUT", "VCF_VCT", "divider to about 19 mV/oct")
    gr.trim("500", "VCF_VCT", "VCF_VC", "filter scale trim")
    gr.R("560 +3300ppm/K", "VCF_VC", "GND", "tempco resistor: tracks the 3109's PTAT law", fp=AXIAL)

    # ------------------------------------------------------------------ band 3: switches, outputs, power
    y0 = 426
    s.text("SLOPE, SYNC AND PART ROUTING  (DG412: switch on when IN is high)", 35, y0 + 12, 2.5, True)
    dg1, dg2 = refs("U"), refs("U")
    xs = [55, 100, 145, 190, 235]
    units1 = [(1, {"1": gl(G("SLOPE24")), "2": "VCF_OUTSEL", "3": "VCF_OUT4"}),
              (4, {"16": gl(G("SLOPE12")), "15": "VCF_OUTSEL", "14": "VCF_OUT2"}),
              (3, {"9": gl(G("SYNC")), "10": "VCO2_SYNC_IN", "11": "SYNC_C"}),
              (2, {"8": "GND", "7": "GND", "6": "GND"}),
              (5, {"12": "+5V", "13": "+15V", "4": "-15V", "5": "GND"})]
    units2 = [(1, {"1": gl(G("ROUTE_U")), "2": gl("UPPER_L"), "3": "OUTL_I"}),
              (4, {"16": gl(G("ROUTE_U")), "15": gl("UPPER_R"), "14": "OUTR_I"}),
              (3, {"9": gl(G("ROUTE_L")), "10": gl("LOWER_L"), "11": "OUTL_I"}),
              (2, {"8": gl(G("ROUTE_L")), "7": gl("LOWER_R"), "6": "OUTR_I"}),
              (5, {"12": "+5V", "13": "+15V", "4": "-15V", "5": "GND"})]
    for (u, m), x in zip(units1, xs):
        ic(s, refs, "Analog_Switch:DG412xY", "DG412", x, y0 + 45, m, SO16, "slope 24/12 dB, sync on/off", ref=dg1, unit=u, glob=globs)
    for (u, m), x in zip(units2, xs):
        ic(s, refs, "Analog_Switch:DG412xY", "DG412", x, y0 + 105, m, SO16, "part routing", ref=dg2, unit=u, glob=globs)
    s.text("slope 24 / 12 dB and sync", 40, y0 + 28, 1.5)
    s.text("part routing: output currents to the Upper or Lower bus", 40, y0 + 85, 1.5)

    gr = Grid(s, refs, 330, y0 + 15)
    gr.title("Output VCAs (current out onto the part buses)")
    gr.R("100k", "VCF_OUTSEL", "GND", "holds the node while switching")
    gr.R("33k", "VCF_OUTSEL", "VCAL_IIN", "+-3.4 V -> +-100 uA")
    gr.R("33k", "VCF_OUTSEL", "VCAR_IIN", "")
    for nm, cv in (("VCAL", "VCAL_CV"), ("VCAR", "VCAR_CV")):
        gr.R("1k", gl(G(cv)), nm + "_VC", "", glob=globs)
        gr.R("2.49k", nm + "_VC", "GND", "")
        gr.C("100n", nm + "_VC", "GND", "")
    gr = Grid(s, refs, 625, y0 + 15)
    gr.title("Switch and op-amp decoupling")
    decouple(gr, ["+15V", "-15V", "+15V", "-15V", "+5V", "+5V", "+15V", "-15V", "+15V", "-15V"])
    gr = Grid(s, refs, 710, y0 + 15)
    gr.title("Voice bulk")
    gr.C("10u", "+15V", "GND", "voice bulk", fp=C1206)
    gr.C("10u", "GND", "-15V", "voice bulk", fp=C1206)
    s.text("OP-AMP SUPPLIES", 700, y0 + 50, 2.0, True)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", 720, y0 + 85, {"4": "+15V", "11": "-15V"}, SO14, "", ref=tl_a, unit=5)
    ic(s, refs, "Amplifier_Operational:TL074", "TL074", 770, y0 + 85, {"4": "+15V", "11": "-15V"}, SO14, "", ref=tl_b, unit=5)
    s._globals = globs
    return s

# =============================================================================== control
def control_sheet():
    s = kigen.Sheet(src, "Saturn 16 voice card - control", "control.kicad_sch", paper="A3", project=PROJECT)
    refs = Refs(50)
    s.text("CONTROL: Pico 2 (RP2350), 3 x AD5676R DACs (0-5 V), 3 x 74HC595 for the analog switches", 20, 18, 2.5, True)
    pico = {"1": "REPLY_TX", "2": None, "3": "GND", "4": None, "5": None, "6": None, "7": None, "8": "GND", "9": None, "10": None,
            "11": "DAC_CS0", "12": "DAC_CS1", "13": "GND", "14": "DAC_SCK", "15": "DAC_MOSI", "16": "DAC_CS2", "17": "SR_LATCH",
            "18": "GND", "19": "V0_VCO1_EDGE", "20": "V0_VCO2_EDGE",
            "40": None, "39": "VSYS", "38": "GND", "37": None, "36": "+3V3", "35": None, "34": "ID2", "33": "GND",
            "32": "ID1", "31": "ID0", "30": None, "29": None, "28": "GND", "27": None, "26": "V1_VCO2_EDGE",
            "25": "V1_VCO1_EDGE", "24": "BUS_SCK_R", "23": "GND", "22": "BUS_CS_R", "21": "BUS_MOSI_R"}
    globs = {"VSYS", "V0_VCO1_EDGE", "V0_VCO2_EDGE", "V1_VCO1_EDGE", "V1_VCO2_EDGE", "ID0", "ID1", "ID2"}
    ic(s, refs, "Saturn16:RaspberryPi_Pico2", "Pico 2", 60, 85, pico, "Saturn16:RaspberryPi_Pico_Socketed",
       "RP2350 module; GP0 reply, GP8/9/12 DAC CS, GP10/11 SPI1, GP13 latch, GP14/15/19/20 VCO counters, GP16-18 bus, GP26-28 slot id", glob=globs, ref="A1")
    s.text("Bus from the master (SPI mode 3, receive only)", 110, 40, 1.5, True)
    gr = Grid(s, refs, 140, 48)
    gr.R("100", "BUS_MOSI", "BUS_MOSI_R", "series termination", glob={"BUS_MOSI"})
    gr.R("100", "BUS_SCK", "BUS_SCK_R", "", glob={"BUS_SCK"})
    gr.R("100", "BUS_CS", "BUS_CS_R", "this slot's chip select", glob={"BUS_CS"})
    gr.title("Slot number pull-ups (backplane straps to GND)")
    for i in range(3): gr.R("10k", "+3V3", f"ID{i}", "", glob={f"ID{i}"})
    gr.title("Pico 2 supply decoupling")
    gr.C("10u", "+3V3", "GND", "", fp=C1206)
    gr.C("100n", "+3V3", "GND", "")
    # reply buffer
    s.text("Reply line: open drain, shared by all cards", 110, 120, 1.5, True)
    ic(s, refs, "74xGxx:74LVC1G07", "74LVC1G07", 140, 135, {"1": None, "2": "REPLY_TX", "3": "GND", "4": "REPLY", "5": "+3V3"},
       "Package_TO_SOT_SMD:SOT-23-5", "open-drain reply driver", glob={"REPLY"})
    gr = Grid(s, refs, 180, 128)
    gr.C("100n", "+3V3", "GND", "decoupling")

    # DACs
    s.text("DACs (AD5676R, internal 2.5 V reference, gain 2: 0-5 V)", 230, 30, 1.8, True)
    chans = [["V0_PITCH1_CV", "V0_PITCH2_CV", "V0_PW1_CV", "V0_PW2_CV", "V0_LEVEL1_CV", "V0_LEVEL2_CV", "V0_XMOD_CV", "V0_HPF_CV"],
             ["V1_PITCH1_CV", "V1_PITCH2_CV", "V1_PW1_CV", "V1_PW2_CV", "V1_LEVEL1_CV", "V1_LEVEL2_CV", "V1_XMOD_CV", "V1_HPF_CV"],
             ["V0_VCF_CV", "V0_RES_CV", "V0_VCAL_CV", "V0_VCAR_CV", "V1_VCF_CV", "V1_RES_CV", "V1_VCAL_CV", "V1_VCAR_CV"]]
    vout = ["2", "1", "20", "19", "12", "11", "10", "9"]
    for c in range(3):
        m = {"3": "+5VA", "4": "+3V3", "5": f"DAC_CS{c}", "6": "DAC_SCK", "7": "DAC_MOSI", "16": None, "8": "+3V3",
             "14": "GND", "15": "GND", "17": "+3V3", "18": None, "13": "GND"}
        for i, pn in enumerate(vout): m[pn] = chans[c][i]
        ic(s, refs, "Saturn16:AD5676R", "AD5676R", 260, 60 + c * 60, m, "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm",
           ["voice 0 CVs", "voice 1 CVs", "filter, resonance, output CVs"][c], glob=set(chans[c]))
    gr = Grid(s, refs, 330, 45)
    gr.title("DAC decoupling")
    for c in range(3):
        gr.C("10u", "+5VA", "GND", "", fp=C1206); gr.C("100n", "+5VA", "GND", ""); gr.C("100n", "+3V3", "GND", "")

    # shift registers
    s.text("Switch control: 3 x 74HC595 on the DAC SPI bus, latched by GP13", 20, 175, 1.8, True)
    bits = ["V0_VCO1_A0", "V0_VCO1_A1", "V0_VCO2_A0", "V0_VCO2_A1", "V0_SYNC", "V0_SLOPE24", "V0_SLOPE12", "V0_ROUTE_U",
            "V0_ROUTE_L", None, None, None,
            "V1_VCO1_A0", "V1_VCO1_A1", "V1_VCO2_A0", "V1_VCO2_A1", "V1_SYNC", "V1_SLOPE24", "V1_SLOPE12", "V1_ROUTE_U",
            "V1_ROUTE_L", None, None, None]
    q = ["15", "1", "2", "3", "4", "5", "6", "7"]   # QA..QH
    ser = ["DAC_MOSI", "SR_D1", "SR_D2"]
    for c in range(3):
        m = {"14": ser[c], "11": "DAC_SCK", "12": "SR_LATCH", "10": "+3V3", "13": "GND", "16": "+3V3", "8": "GND",
             "9": ser[c + 1] if c < 2 else None}
        for i, pn in enumerate(q): m[pn] = bits[c * 8 + i]
        ic(s, refs, "74xx:74HC595", "74HC595", 60 + c * 95, 215, m, SO16, f"switch bits {8*c}-{8*c+7}",
           glob={b for b in bits if b})
    gr = Grid(s, refs, 330, 205)
    gr.title("Shift register decoupling")
    for c in range(3): gr.C("100n", "+3V3", "GND", "")
    return s

# =============================================================================== power
def power_sheet():
    s = kigen.Sheet(src, "Saturn 16 voice card - power and backplane", "power.kicad_sch", paper="A3", project=PROJECT)
    refs = Refs(0)
    s.text("POWER AND BACKPLANE  (DIN 41612 type C, 2 x 32, rows a and c)", 20, 18, 2.5, True)
    m = {}
    def rows(nums, net):
        for r in nums:
            for col in "ac": m[f"{col}{r}"] = net
    rows([1, 2], "+15V"); rows([3], "GND"); rows([4, 5], "-15V"); rows([6], "GND"); rows([7], "+5V"); rows([8], "GND")
    m.update({"a9": "BUS_SCK", "c9": "GND", "a10": "BUS_MOSI", "c10": "GND", "a11": "BUS_CS", "c11": "REPLY",
              "a12": "ID0", "c12": "ID1", "a13": "ID2", "c13": "GND", "a14": "NOISE", "c14": "GND",
              "a15": "UPPER_L", "c15": "UPPER_R", "a16": "GND", "c16": "GND", "a17": "LOWER_L", "c17": "LOWER_R"})
    rows([18], "GND")
    for r in range(19, 32): rows([r], None)
    rows([32], "GND")
    sig = {"BUS_SCK", "BUS_MOSI", "BUS_CS", "REPLY", "ID0", "ID1", "ID2", "NOISE", "UPPER_L", "UPPER_R", "LOWER_L", "LOWER_R"}
    ic(s, refs, "Connector:DIN41612_02x32_AC", "DIN41612 C 2x32 male", 60, 110, m,
       "Connector_DIN:DIN41612_C_2x32_Male_Horizontal_THT", "backplane connector", glob=sig, ref="J1")
    # power flags
    s.text("Supply entry", 140, 40, 1.8, True)
    for i, net in enumerate(["+15V", "-15V", "+5V", "GND"]):
        p = s.add("power:PWR_FLAG", f"#FLG0{i+1}", "PWR_FLAG", 150 + i * 15, 50)
        s.power(p, "1", net); FLAGS.append(net)
    gr = Grid(s, refs, 170, 70)
    gr.title("Bulk decoupling")
    gr.C("22u 25V", "+15V", "GND", "", fp="Capacitor_SMD:C_1210_3225Metric")
    gr.C("22u 25V", "GND", "-15V", "", fp="Capacitor_SMD:C_1210_3225Metric")
    gr.C("10u", "+5V", "GND", "", fp=C1206)

    s.text("+5 V analog for the DACs", 140, 115, 1.8, True)
    ic(s, refs, "Regulator_Linear:LM78M05_TO252", "L78M05", 160, 135, {"1": "+15V", "2": "GND", "3": "+5VA"},
       "Package_TO_SOT_SMD:TO-252-2", "+5VA from +15 V (about 30 mA)")
    gr = Grid(s, refs, 210, 128)
    gr.C("330n", "+15V", "GND", "regulator input")
    gr.C("10u", "+5VA", "GND", "regulator output", fp=C1206)

    s.text("-10 V reference (VCO offsets, filter CV offsets)", 140, 165, 1.8, True)
    ic(s, refs, "Saturn16:LM4040DBZ-10", "LM4040-10", 160, 185, {"1": "GND", "2": "-10V"}, SOT23, "shunt reference")
    p = s.add("power:PWR_FLAG", "#FLG05", "PWR_FLAG", 180, 200); s.power(p, "1", "-10V"); FLAGS.append("-10V")
    gr = Grid(s, refs, 210, 178)
    gr.R("4.99k", "-15V", "-10V", "1 mA bias")
    gr.C("1u", "GND", "-10V", "")

    s.text("Pico 2 supply: +5 V through a Schottky (USB can power it while programming)", 140, 215, 1.8, True)
    gr = Grid(s, refs, 180, 228)
    d = refs("D")
    p = s.add("Device:D_Schottky", d, "SS14", 160, 228, rot=0, footprint="Diode_SMD:D_SMA")
    s.power(p, "2", "+5V"); s.label(p, "1", "VSYS", glob=True)
    BOM.append((d, "SS14", "Diode_SMD:D_SMA", "keeps USB power off the +5 V rail"))
    p = s.add("power:PWR_FLAG", "#FLG06", "PWR_FLAG", 190, 240); s.label(p, "1", "VSYS", glob=True); FLAGS.append("VSYS")
    return s

# =============================================================================== project
def main():
    import uuid
    root_uuid = kigen.uid("root")
    sheets = [("Power and backplane", power_sheet()), ("Control", control_sheet()), ("Voice 0", voice_sheet(0)), ("Voice 1", voice_sheet(1))]
    root = kigen.Sheet(src, "Saturn 16 voice card", f"{PROJECT}.kicad_sch", paper="A3", project=PROJECT)
    root.text("SATURN 16 VOICE CARD  (2 voices)", 20, 25, 4, True)
    notes = [
        "Two Jupiter-8 style voices: 2 x AS3340 VCO, AS3109 4-pole VCF, AS2164 VCAs, voltage-controlled HPF.",
        "A Raspberry Pi Pico 2 (RP2350) writes 24 control voltages through 3 x AD5676R DACs at 10 kHz",
        "and sets the analog switches through 3 x 74HC595. Firmware: firmware/card_rp2350, firmware/core/VoiceCard.",
        "",
        "Status: PROVISIONAL (rev A). Build and measure one voice on a breadboard before ordering boards.",
        "Values to confirm on the breadboard: AS3109 stage polarity and resonance sign, VCF input level,",
        "sine shaper, AS3340 tempco trim (RZ). See hardware/voice-card/DESIGN.md.",
    ]
    for i, n in enumerate(notes): root.text(n, 20, 40 + i * 6, 2.0)
    sym = []
    for i, (name, sh) in enumerate(sheets):
        su = kigen.uid("sheet", sh.filename)
        sym.append((name, sh.filename, 30 + (i % 2) * 120, 100 + (i // 2) * 50, 90, 35, su, str(i + 2)))
    with open(os.path.join(OUT, f"{PROJECT}.kicad_sch"), "w") as fh:
        fh.write(root.render(root_uuid, None, "1", sym))
    report = []
    for (name, sh), (_, fn, *_r, su, pg) in zip(sheets, sym):
        with open(os.path.join(OUT, fn), "w") as fh:
            fh.write(sh.render(root_uuid, su, pg))
        un = sh.unconnected()
        if un: report.append(f"{fn}: unconnected pins {un}")
    # project files
    json.dump({"meta": {"filename": f"{PROJECT}.kicad_pro", "version": 1},
               "sheets": [[kigen.uid("sheet", sh.filename), name] for name, sh in sheets]},
              open(os.path.join(OUT, f"{PROJECT}.kicad_pro"), "w"), indent=2)
    open(os.path.join(OUT, "sym-lib-table"), "w").write(
        '(sym_lib_table\n  (lib (name "Saturn16")(type "KiCad")(uri "${KIPRJMOD}/Saturn16.kicad_sym")(options "")(descr "Saturn 16 parts"))\n)\n')
    open(os.path.join(OUT, "fp-lib-table"), "w").write(
        '(fp_lib_table\n  (lib (name "Saturn16")(type "KiCad")(uri "${KIPRJMOD}/Saturn16.pretty")(options "")(descr "Saturn 16 footprints"))\n)\n')
    # BOM
    with open(os.path.join(OUT, "bom.csv"), "w", newline="") as fh:
        w = csv.writer(fh); w.writerow(["Reference", "Value", "Footprint", "Note"])
        for row in sorted(BOM, key=lambda r: (r[0].rstrip("0123456789"), int("".join(ch for ch in r[0] if ch.isdigit()) or 0))):
            w.writerow(row)
    open(os.path.join(OUT, "flagged-nets.txt"), "w").write("\n".join(sorted(set(FLAGS))) + "\n")
    print("\n".join(report) if report else "all pins connected or marked")
    print(f"{len(BOM)} BOM lines")

main()
