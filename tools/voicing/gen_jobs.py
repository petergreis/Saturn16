#!/usr/bin/env python3
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Generates the Jup-8 V measurement jobs for the voicing runner."""
import json
import sys
from pathlib import Path

OUT = Path(sys.argv[1] if len(sys.argv) > 1 else "jobs")
OUT.mkdir(parents=True, exist_ok=True)

# Everything that would colour a measurement is switched off.
NEUTRAL = {
    "fx_section_on_off": "Off",
    "arpeggiator_on_off": "Off",
    "dispersion": "Custom",
    "pitch_dispersion": 0.0, "pulse_width_dispersion": 0.0, "envelopes_dispersion": 0.0,
    "cutoff_dispersion": 0.0, "resonance_dispersion": 0.0, "modulations_dispersion": 0.0,
    "lfo_mod_vco_amount": 0.0, "lfo_mod_vcf_amount": 0.0, "vcf_lfo_1_modulation_amount": 0.0,
    "vca_lfo_1_modulation_amount": 0.0, "vco_lfo_modulation_st": 0.0, "vco_envelope_modulation_st": 0.0,
    "velocity_modulation_amount_1": 0.5, "velocity_modulation_amount_2": 0.5, "velocity_modulation_amount_3": 0.5,
    "mod_wheel": 0.0,
    "vco_cross_modulation": 0.0, "vco_sync": "Off", "vco_2_fine_tune_st": 0.5, "vco_2_coarse_st": 12 / 36,
    "vco_1_coarse": "8'", "vco_pulse_width_modulation": 0.0, "vco_pulse_width_mode": "Manual",
    "pan_spread": 0.0, "portamento_on_off": "Off", "voice_assign": "Poly 1",
    "hpf_cutoff_hz": 0.0,
    "vcf_envelope_modulation": 0.0, "vcf_kybd_follow_amount": 0.0, "vcf_resonance": 0.0, "vcf_slope": 1.0,
    "envelope_1_attack_ms": 0.0, "envelope_1_decay_ms": 0.3, "envelope_1_sustain": 1.0, "envelope_1_release_ms": 0.2,
    "envelope_1_kybd_follow": "Off", "envelope_1_polarity": "Off",
    "envelope_2_attack_ms": 0.0, "envelope_2_decay_ms": 0.3, "envelope_2_sustain": 1.0, "envelope_2_release_ms": 0.2,
    "envelope_2_kybd_follow": "Off",
    "vca_envelope_2_mod_amount": 1.0,
    "volume_db": 0.75,
}

NOISE = {"source_mix": 1.0, "vco_2_waveform": "Noise"}
SAW1 = {"source_mix": 0.0, "vco_1_waveform": "Saw", "vcf_cutoff": 1.0}


def p(**extra):
    d = dict(NEUTRAL)
    d.update(extra)
    return d


def job(name, renders):
    data = {"name": name, "plugin": "Jup-8", "sample_rate": 48000, "buffer_size": 256,
            "warmup": 0.5, "renders": renders}
    (OUT / f"{name}.json").write_text(json.dumps(data, indent=1))


# 10: filter response with white noise: cutoff x resonance x slope
cutoffs = [0.1, 0.25, 0.4, 0.55, 0.7, 0.85]
renders = []
for slope, sraw in (("24db", 1.0), ("12db", 0.0)):
    for res in (0.0, 0.5, 0.85):
        for c in cutoffs:
            renders.append({"name": f"vcf-{slope}-r{int(res*100):03d}-c{int(c*100):03d}",
                            "params": p(**NOISE, vcf_cutoff=c, vcf_resonance=res, vcf_slope=sraw),
                            "notes": [[60, 100, 0.05, 3.0]], "duration": 3.2})
job("10-vcf-noise", renders)

# 11: self-oscillation (resonance full, saw input at low level is not possible, so noise)
renders = []
for slope, sraw in (("24db", 1.0), ("12db", 0.0)):
    for c in [0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8]:
        renders.append({"name": f"selfosc-{slope}-c{int(c*100):03d}",
                        "params": p(**NOISE, vcf_cutoff=c, vcf_resonance=1.0, vcf_slope=sraw),
                        "notes": [[60, 100, 0.05, 2.0]], "duration": 2.2})
job("11-vcf-selfosc", renders)

# 12: key follow (100 %) at three notes
renders = []
for kf in (0.0, 0.5, 1.0):
    for note in (36, 60, 84):
        renders.append({"name": f"keyfol-k{int(kf*100):03d}-n{note}",
                        "params": p(**NOISE, vcf_cutoff=0.4, vcf_resonance=0.85, vcf_kybd_follow_amount=kf),
                        "notes": [[note, 100, 0.05, 2.0]], "duration": 2.2})
job("12-vcf-keyfollow", renders)

# 13: envelopes on the VCA (ENV-2), saw with the filter open
renders = []
for a in (0.0, 0.15, 0.25, 0.35, 0.45, 0.55):
    renders.append({"name": f"env-attack-{int(a*100):03d}",
                    "params": p(**SAW1, envelope_2_attack_ms=a, envelope_2_decay_ms=0.3, envelope_2_sustain=1.0),
                    "notes": [[48, 100, 0.1, 6.0]], "duration": 6.5})
for d in (0.15, 0.25, 0.35, 0.45):
    renders.append({"name": f"env-decay-{int(d*100):03d}",
                    "params": p(**SAW1, envelope_2_attack_ms=0.0, envelope_2_decay_ms=d, envelope_2_sustain=0.0),
                    "notes": [[48, 100, 0.1, 6.0]], "duration": 6.5})
for r in (0.15, 0.25, 0.35, 0.45):
    renders.append({"name": f"env-release-{int(r*100):03d}",
                    "params": p(**SAW1, envelope_2_attack_ms=0.0, envelope_2_sustain=1.0, envelope_2_release_ms=r),
                    "notes": [[48, 100, 0.1, 1.0]], "duration": 6.5})
for s in (0.25, 0.5, 0.75):
    renders.append({"name": f"env-sustain-{int(s*100):03d}",
                    "params": p(**SAW1, envelope_2_attack_ms=0.0, envelope_2_decay_ms=0.2, envelope_2_sustain=s),
                    "notes": [[48, 100, 0.1, 2.0]], "duration": 2.5})
job("13-envelopes", renders)

# 14: oscillators (filter open)
renders = []
for w in ("Triangle", "Saw", "Rectangle", "Square"):
    renders.append({"name": f"vco1-{w.lower()}",
                    "params": p(source_mix=0.0, vco_1_waveform=w, vcf_cutoff=1.0),
                    "notes": [[48, 100, 0.05, 1.5]], "duration": 1.7})
for w in ("Sine", "Saw", "Rectangle"):
    renders.append({"name": f"vco2-{w.lower()}",
                    "params": p(source_mix=1.0, vco_2_waveform=w, vcf_cutoff=1.0),
                    "notes": [[48, 100, 0.05, 1.5]], "duration": 1.7})
for x in (0.25, 0.5, 0.75):
    renders.append({"name": f"xmod-{int(x*100):03d}",
                    "params": p(source_mix=0.0, vco_1_waveform="Saw", vco_2_waveform="Saw", vcf_cutoff=1.0,
                                vco_cross_modulation=x),
                    "notes": [[48, 100, 0.05, 1.5]], "duration": 1.7})
renders.append({"name": "sync-vco2-up7",
                "params": p(source_mix=1.0, vco_2_waveform="Saw", vcf_cutoff=1.0, vco_sync="VCO 1",
                            vco_2_coarse_st=19 / 36),
                "notes": [[48, 100, 0.05, 1.5]], "duration": 1.7})
job("14-oscillators", renders)

# 15: resonance law in detail and cross mod measured with VCO-2 in LOW FREQ mode, so the
# pitch of VCO-1 can be tracked over time (depth law, linear or exponential FM)
renders = []
for c in (0.4, 0.6):
    for res in (0.0, 0.2, 0.35, 0.5, 0.65, 0.75, 0.85, 0.92, 0.97):
        renders.append({"name": f"res-c{int(c*100):03d}-r{int(res*100):03d}",
                        "params": p(**NOISE, vcf_cutoff=c, vcf_resonance=res, vcf_slope=1.0),
                        "notes": [[60, 100, 0.05, 3.0]], "duration": 3.2})
LOWX = dict(vco_2_low_freq="Low", vco_1_waveform="Saw", vcf_cutoff=1.0)
for w in ("Sine", "Saw", "Rectangle"):
    renders.append({"name": f"lowvco2-{w.lower()}",
                    "params": p(**LOWX, source_mix=1.0, vco_2_waveform=w),
                    "notes": [[60, 100, 0.05, 4.0]], "duration": 4.2})
for note in (36, 60):
    for x in (0.1, 0.25, 0.5, 0.75, 1.0):
        renders.append({"name": f"xmodlow-n{note}-x{int(x*100):03d}",
                        "params": p(**LOWX, source_mix=0.0, vco_2_waveform="Sine", vco_cross_modulation=x),
                        "notes": [[note, 100, 0.05, 4.0]], "duration": 4.2})
job("15-res-xmod", renders)

print("jobs written to", OUT)
