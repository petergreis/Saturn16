#!/usr/bin/env python3
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Compares Saturn 16 renders with Jup-8 V renders of the same test set.
Usage: compare.py <jup renders folder (with job subfolders)> <saturn renders folder>
"""
import sys, glob, os
import numpy as np, scipy.signal as ss
from scipy.io import wavfile
from scipy.optimize import least_squares, curve_fit

JUP, SAT = sys.argv[1], sys.argv[2]

def find(root, name):
    hits = glob.glob(os.path.join(root, "**", name + ".wav"), recursive=True)
    return hits[0] if hits else None

def load(path):
    sr, x = wavfile.read(path); x = x.astype(np.float64)
    return (x.mean(axis=1) if x.ndim > 1 else x), sr

def psd(x, sr, n=8192):
    f, P = ss.welch(x, sr, nperseg=n); return f, 10 * np.log10(P + 1e-24)

def selfosc(root, slope, c):
    x, sr = load(find(root, f"selfosc-{slope}-c{c:03d}"))
    f, P = psd(x[int(0.8 * sr):int(2.0 * sr)], sr, 16384); i = np.argmax(P[5:]) + 5
    a, b, cc = P[i - 1], P[i], P[i + 1]; d = 0.5 * (a - cc) / (a - 2 * b + cc)
    return f[i] + d * (f[1] - f[0])

def filter_fit(root, slope, r, c, fc):
    f, ref = psd(load(find(root, "vcf-24db-r000-c085"))[0][24000:144000], 48000)
    f, P = psd(load(find(root, f"vcf-{slope}-r{r:03d}-c{c:03d}"))[0][24000:144000], 48000)
    sel = (f > 30) & (f < 3500); H = (P - ref)[sel]; fr = f[sel]; tap = 4 if slope == "24db" else 2
    def err(p):
        k, g, s = p; G = 1 / (1 + 1j * fr / (fc * s))
        return 20 * np.log10(abs(G ** tap / (1 + k * G ** 4))) + g - H
    sol = least_squares(err, [1, 0, 1], bounds=([0, -40, 0.3], [4.3, 40, 3]))
    return sol.x

def envelope(root, name):
    x, sr = load(find(root, name)); w = int(2 / 130.81 * sr)
    return np.sqrt(2 * np.convolve(x ** 2, np.ones(w) / w, "same")), sr

def attack_times(root, v):
    e, sr = envelope(root, f"env-attack-{v}"); seg = e[int(0.1 * sr):]; top = seg.max()
    return [np.argmax(seg >= l * top) / sr * 1000 for l in (0.5, 0.9, 0.99)]

def tau_fit(root, kind, v):
    e, sr = envelope(root, f"env-{kind}-{v}")
    if kind == "decay":
        i0 = int(0.1 * sr); i0 += np.argmax(e[i0:i0 + int(0.03 * sr)]); ref = e[i0]
    else:
        i0 = int(1.1 * sr); ref = np.median(e[i0 - int(0.3 * sr):i0 - int(0.05 * sr)])
    seg = e[i0:i0 + int(5 * sr)] / ref; t = np.arange(len(seg)) / sr; m = seg > 0.02
    (tau, b), _ = curve_fit(lambda t, tau, b: np.maximum((1 + b) * np.exp(-t / tau) - b, 0), t[m], seg[m],
                            p0=[0.05, 0.0], bounds=([1e-4, -0.5], [20, 2]))
    return tau * 1000

def harmonics(root, name):
    x, sr = load(find(root, name)); seg = x[int(0.3 * sr):int(1.5 * sr)]
    X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))); fr = np.fft.rfftfreq(len(seg), 1 / sr)
    m = (fr > 100) & (fr < 160); f0 = fr[m][np.argmax(X[m])]
    H = [20 * np.log10(X[np.abs(fr - k * f0) < 4].max() + 1e-12) for k in range(1, 6)]
    return [h - H[0] for h in H[1:]], np.abs(seg).max()

print("SELF-OSCILLATION PITCH (Hz)            Jup-8 V   Saturn 16   diff (cents)")
cmap = {}
for slope in ("24db", "12db"):
    for c in (20, 30, 40, 50, 60, 70, 80):
        j, s = selfosc(JUP, slope, c), selfosc(SAT, slope, c)
        cmap[c] = j
        print(f"  {slope} cutoff {c / 100:.2f}                      {j:8.1f}   {s:9.1f}   {1200 * np.log2(s / j):+7.0f}")

cs = np.array([k / 100 for k in cmap]); poly = np.polyfit(cs, np.log2(list(cmap.values())), 2)
fcmap = lambda c: 2 ** np.polyval(poly, c)
print("\nFILTER FIT (feedback k / gain dB / cutoff scale)   Jup-8 V            Saturn 16")
for slope in ("24db", "12db"):
    for r in (0, 50, 85):
        for c in (25, 40, 55):
            j = filter_fit(JUP, slope, r, c, fcmap(c / 100)); s = filter_fit(SAT, slope, r, c, fcmap(c / 100))
            print(f"  {slope} res {r / 100:.2f} cutoff {c / 100:.2f}     k {j[0]:.2f} {j[1]:+5.1f} x{j[2]:.2f}     k {s[0]:.2f} {s[1]:+5.1f} x{s[2]:.2f}")

print("\nENVELOPES                                   Jup-8 V                 Saturn 16")
for v in ("025", "035", "045", "055"):
    j, s = attack_times(JUP, v), attack_times(SAT, v)
    print(f"  attack {v}: t50/t90/t99 ms   {j[0]:6.1f} {j[1]:6.1f} {j[2]:6.1f}    {s[0]:6.1f} {s[1]:6.1f} {s[2]:6.1f}")
for kind in ("decay", "release"):
    for v in ("025", "035", "045"):
        print(f"  {kind:7s} {v}: time constant ms     {tau_fit(JUP, kind, v):8.1f}             {tau_fit(SAT, kind, v):8.1f}")

print("\nOSCILLATORS: harmonics 2-5 re fundamental (dB), peak level")
for n in ("vco1-saw", "vco1-square", "vco1-triangle", "vco2-sine"):
    (j, jp), (s, sp) = harmonics(JUP, n), harmonics(SAT, n)
    print(f"  {n:14s} Jup {' '.join(f'{v:6.1f}' for v in j)}  pk {jp:.2f} | Saturn {' '.join(f'{v:6.1f}' for v in s)}  pk {sp:.2f}")
