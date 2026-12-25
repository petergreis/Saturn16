"""Writes the project symbol library (Saturn16.kicad_sym) and footprint library (Saturn16.pretty)
for the parts the KiCad standard libraries don't have. Pinouts are from the manufacturers'
datasheets (sources in hardware/README.md)."""
import math, os, sys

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

SO16 = "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm"
P, I, O, W, PO, B = "passive", "input", "output", "power_in", "power_out", "bidirectional"

syms = []
syms.append(symbol("AS3109", "U", "AS3109", SO16, "https://www.alfarzpp.lv",
    "Alfa AS3109 4-pole VCF (IR3109 equivalent), DIP-16/SOIC-16",
    [("2", "IN1", P), ("3", "C1", P), ("4", "OUT1", O), ("5", "IN2", P), ("6", "C2", P), ("7", "OUT2", O), ("9", "VC", I), ("1", "GND", W)],
    [("10", "IN3", P), ("11", "C3", P), ("12", "OUT3", O), ("13", "IN4", P), ("14", "C4", P), ("15", "OUT4", O), ("16", "VCC", W), ("8", "VEE", W)],
    width=17.78))
syms.append(symbol("AS2164", "U", "AS2164", SO16, "https://www.alfarzpp.lv",
    "Alfa AS2164 quad exponential VCA (SSM2164 / SSI2164 / V2164 pinout), -33 mV/dB",
    [("2", "IIN1", P), ("3", "VC1", I), ("4", "IOUT1", P), ("7", "IIN2", P), ("6", "VC2", I), ("5", "IOUT2", P), ("1", "MODE", P), ("8", "GND", W)],
    [("10", "IIN3", P), ("11", "VC3", I), ("12", "IOUT3", P), ("15", "IIN4", P), ("14", "VC4", I), ("13", "IOUT4", P), ("16", "V+", W), ("9", "V-", W)],
    width=17.78))
syms.append(symbol("AD5676R", "U", "AD5676R", "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm",
    "https://www.analog.com/media/en/technical-documentation/data-sheets/ad5672r_5676r.pdf",
    "Octal 16-bit nanoDAC+ with 2.5 V reference, SPI (TSSOP-20)",
    [("3", "VDD", W), ("4", "VLOGIC", W), ("5", "~{SYNC}", I), ("6", "SCLK", I), ("7", "SDI", I), ("16", "SDO", O), ("8", "GAIN", I), ("14", "RSTSEL", I), ("15", "~{LDAC}", I), ("17", "~{RESET}", I), ("18", "VREF", P), ("13", "GND", W)],
    [("2", "VOUT0", O), ("1", "VOUT1", O), ("20", "VOUT2", O), ("19", "VOUT3", O), ("12", "VOUT4", O), ("11", "VOUT5", O), ("10", "VOUT6", O), ("9", "VOUT7", O)],
    width=17.78))
syms.append(symbol("DG409", "U", "DG409", SO16, "https://www.vishay.com/docs/70062/dg408.pdf",
    "Dual 4-channel analog multiplexer, +-15 V, TTL logic (A1 A0: 00 = S1 ... 11 = S4)",
    [("4", "S1A", P), ("5", "S2A", P), ("6", "S3A", P), ("7", "S4A", P), ("1", "A0", I), ("16", "A1", I), ("2", "EN", I), ("15", "GND", W)],
    [("8", "DA", P), ("13", "S1B", P), ("12", "S2B", P), ("11", "S3B", P), ("10", "S4B", P), ("9", "DB", P), ("14", "V+", W), ("3", "V-", W)],
    width=15.24))

# Raspberry Pi Pico 2 module, physical pin numbers 1-40
pico_left = [("1", "GP0", B), ("2", "GP1", B), ("3", "GND", W), ("4", "GP2", B), ("5", "GP3", B), ("6", "GP4", B), ("7", "GP5", B),
             ("8", "GND", W), ("9", "GP6", B), ("10", "GP7", B), ("11", "GP8", B), ("12", "GP9", B), ("13", "GND", W),
             ("14", "GP10", B), ("15", "GP11", B), ("16", "GP12", B), ("17", "GP13", B), ("18", "GND", W), ("19", "GP14", B), ("20", "GP15", B)]
pico_right = [("40", "VBUS", P), ("39", "VSYS", W), ("38", "GND", W), ("37", "3V3_EN", I), ("36", "3V3", PO), ("35", "ADC_VREF", P),
              ("34", "GP28", B), ("33", "AGND", W), ("32", "GP27", B), ("31", "GP26", B), ("30", "RUN", I), ("29", "GP22", B),
              ("28", "GND", W), ("27", "GP21", B), ("26", "GP20", B), ("25", "GP19", B), ("24", "GP18", B), ("23", "GND", W),
              ("22", "GP17", B), ("21", "GP16", B)]
syms.append(symbol("RaspberryPi_Pico2", "A", "Pico 2", "Saturn16:RaspberryPi_Pico_Socketed",
    "https://datasheets.raspberrypi.com/pico/pico-2-datasheet.pdf",
    "Raspberry Pi Pico 2 (RP2350A) module on two 1x20 sockets", pico_left, pico_right, width=20.32))

EXTRA_SYMBOLS = []   # copies of standard symbols, set by build.py

def write_lib(path):
    with open(path, "w") as fh:
        fh.write("(kicad_symbol_lib (version 20220914) (generator saturn16_mklib)\n")
        fh.write("\n".join(syms + ["  " + e for e in EXTRA_SYMBOLS]))
        fh.write("\n)\n")

def write_pico_footprint(folder):
    os.makedirs(folder, exist_ok=True)
    pads = []
    for i in range(20):  # left column, pin 1 at the top
        pads.append((str(i + 1), -8.89, -24.13 + 2.54 * i))
    for i in range(20):  # right column, pin 21 at the bottom
        pads.append((str(21 + i), 8.89, 24.13 - 2.54 * i))
    lines = ['(footprint "RaspberryPi_Pico_Socketed" (version 20221018) (generator saturn16_mklib) (layer "F.Cu")',
             '  (descr "Raspberry Pi Pico / Pico 2 on two 1x20 2.54 mm sockets, rows 17.78 mm apart")',
             '  (attr through_hole)',
             '  (fp_text reference "REF**" (at 0 -27) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))',
             '  (fp_text value "RaspberryPi_Pico_Socketed" (at 0 27) (layer "F.Fab") (effects (font (size 1 1) (thickness 0.15))))',
             '  (fp_rect (start -10.5 -25.5) (end 10.5 25.5) (stroke (width 0.12) (type solid)) (fill none) (layer "F.SilkS"))',
             '  (fp_rect (start -10.5 -25.5) (end 10.5 25.5) (stroke (width 0.05) (type solid)) (fill none) (layer "F.CrtYd"))',
             '  (fp_line (start -3 -25.5) (end 3 -25.5) (stroke (width 0.3) (type solid)) (layer "F.SilkS"))']
    for num, x, y in pads:
        shape = "rect" if num == "1" else "circle"
        lines.append(f'  (pad "{num}" thru_hole {shape} (at {x} {y:.2f}) (size 1.7 1.7) (drill 1.0) (layers "*.Cu" "*.Mask"))')
    lines.append(')')
    open(os.path.join(folder, "RaspberryPi_Pico_Socketed.kicad_mod"), "w").write("\n".join(lines) + "\n")

if __name__ == "__main__":
    out = sys.argv[1]
    write_lib(os.path.join(out, "Saturn16.kicad_sym"))
    write_pico_footprint(os.path.join(out, "Saturn16.pretty"))
    print("library written")
