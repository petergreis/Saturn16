#!/usr/bin/env python3
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Job 15: resonance law in detail, and cross mod measured as VCO-1 pitch over time while
VCO-2 runs in LOW FREQ mode.
Usage: compare_res_xmod.py <jup renders folder> <saturn renders folder>
"""
import sys, glob, os
import numpy as np, scipy.signal as ss
from scipy.io import wavfile
from scipy.optimize import least_squares

JUP, SAT = sys.argv[1], sys.argv[2]

def find(root, name):
    hits = glob.glob(os.path.join(root, "**", name + ".wav"), recursive=True)
    return hits[0] if hits else None

def load(path):
    sr, x = wavfile.read(path); x = x.astype(np.float64)
    return (x.mean(axis=1) if x.ndim > 1 else x), sr

def psd(x, sr, n=8192):
    f, P = ss.welch(x, sr, nperseg=n); return f, 10 * np.log10(P + 1e-24)

def selfosc_hz(root, c):
    x, sr = load(find(root, f"selfosc-24db-c{c:03d}"))
    f, P = psd(x[int(0.8 * sr):int(2.0 * sr)], sr, 16384); return f[np.argmax(P[5:]) + 5]

def res_metrics(root, c, r, fc):
    f, P0 = psd(load(find(root, f"res-c{c:03d}-r000"))[0][24000:144000], 48000)
    f, P = psd(load(find(root, f"res-c{c:03d}-r{r:03d}"))[0][24000:144000], 48000)
    D = P - P0
    band = (f > fc / 2) & (f < fc * 2)
    peak = D[band].max()
    low = D[(f > 30) & (f < fc / 8)].mean() if fc / 8 > 40 else np.nan
    # k from the 4-pole model, fitted to the change relative to resonance 0
    sel = (f > 30) & (f < min(4 * fc, 8000)); fr = f[sel]; H = D[sel]
    def err(p):
        k, g = p; G = 1 / (1 + 1j * fr / fc)
        return 20 * np.log10(abs(1 / (1 + k * G ** 4))) + g - H
    k = least_squares(err, [1, 0], bounds=([0, -40], [4.5, 40])).x[0]
    return peak, low, k

def vco1_pitch(path):
    """Instantaneous frequency of a saw from its resets (time, Hz)."""
    x, sr = load(path); x = x[int(0.3 * sr):int(4.0 * sr)]
    d = np.diff(x); sign = -1 if abs(d.min()) > abs(d.max()) else 1
    jumps = np.where(sign * d > 0.5 * sign * (d.max() if sign > 0 else d.min()))[0]
    jumps = jumps[np.insert(np.diff(jumps) > 4, 0, True)]
    t = jumps[1:] / sr; hz = sr / np.diff(jumps)
    return t, hz

def low_vco2_hz(root):
    x, sr = load(find(root, "lowvco2-sine")); x = x[int(0.3 * sr):int(4.0 * sr)] - x.mean()
    z = np.where((x[:-1] < 0) & (x[1:] >= 0))[0]
    return sr * (len(z) - 1) / (z[-1] - z[0]) if len(z) > 1 else float("nan")

print("SELF-OSCILLATION reference (cutoff 0.40 / 0.60), Hz")
fc = {}
for c in (40, 60):
    fc[c] = selfosc_hz(JUP, c); print(f"  {c / 100:.2f}: Jup {fc[c]:.0f}   Saturn {selfosc_hz(SAT, c):.0f}")

print("\nRESONANCE (24 dB, noise): peak over res 0 (dB) / bass change (dB) / fitted k")
print("  cutoff res      Jup-8 V                 Saturn 16")
for c in (40, 60):
    for r in (20, 35, 50, 65, 75, 85, 92, 97):
        j = res_metrics(JUP, c, r, fc[c]); s = res_metrics(SAT, c, r, fc[c])
        print(f"  {c / 100:.2f}  {r / 100:.2f}   {j[0]:5.1f} {j[1]:5.1f}  k {j[2]:4.2f}     {s[0]:5.1f} {s[1]:5.1f}  k {s[2]:4.2f}")

print("\nVCO-2 LOW FREQ, sine at C4:  Jup %.3f Hz   Saturn %.3f Hz" % (low_vco2_hz(JUP), low_vco2_hz(SAT)))

print("\nCROSS MOD (VCO-2 low-freq sine -> VCO-1 saw), fitted over time")
print("  exp model: log2 f = a + b sin(wt+p); lin model: f = a + b sin(wt+p)")
print("  note amt   Jup: depth st / centre shift st / rms err exp, lin      Saturn")
def fit_xmod(root, note, x, w2):
    p = find(root, f"xmodlow-n{note}-x{x:03d}")
    if not p: return "missing"
    t, hz = vco1_pitch(p)
    tg = np.arange(t[0], t[-1], 0.002); f = np.interp(tg, t, hz)
    base = 440 * 2 ** ((note - 69) / 12)
    # VCO-2's low-frequency rate may follow the keyboard: search for the best rate
    best = None
    for w in w2 * 2 ** np.linspace(-3, 3, 1201):
        A = np.column_stack([np.ones_like(tg), np.sin(w * tg), np.cos(w * tg)])
        ce, re, *_ = np.linalg.lstsq(A, np.log2(f), rcond=None)
        if best is None or re[0] < best[0]: best = (re[0], w, A, ce)
    _, w, A, ce = best
    cl, rl, *_ = np.linalg.lstsq(A, f, rcond=None)
    ee = np.sqrt(np.mean((A @ ce - np.log2(f)) ** 2)) * 12
    el = np.sqrt(np.mean((np.log2(np.maximum(A @ cl, 1)) - np.log2(f)) ** 2)) * 12
    return f"{12 * np.hypot(ce[1], ce[2]):6.2f} {12 * (ce[0] - np.log2(base)):+6.2f}  {ee:5.2f} {el:5.2f}  @{w / 2 / np.pi:5.2f}Hz"
wj, ws = 2 * np.pi * low_vco2_hz(JUP), 2 * np.pi * low_vco2_hz(SAT)
for note in (36, 60):
    for x in (10, 25, 50, 75, 100):
        print(f"  {note}  {x / 100:.2f}   {fit_xmod(JUP, note, x, wj)}   |  {fit_xmod(SAT, note, x, ws)}")
