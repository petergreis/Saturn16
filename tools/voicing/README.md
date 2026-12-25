# Voicing tools

These tools measure a reference instrument and Saturn 16 with the same test settings, so the
engine's filter, envelopes and oscillators can be matched to it.

The first reference is **Arturia Jup-8 V4**, a software emulation of the Jupiter-8. It is
convenient and exactly repeatable, but it is not the hardware: treat these results as a
starting point, and re-run the same jobs on a real Jupiter-8 or MKS-80 (Rev 4) when possible.

## How it works

1. `runner.py` runs on the Mac. It loads the reference plugin offline with
   [pedalboard](https://github.com/spotify/pedalboard) (no GUI), watches `jobs/` for JSON job
   files, and writes WAV renders plus a report to `renders/<job>/`. Jobs are data only:
   parameter values and MIDI notes. The runner restarts itself when `runner.py` changes.
   Start it with `bash start.sh` (the first run installs pedalboard into `.venv/`).
2. `gen_jobs.py` writes the measurement jobs (filter, self-oscillation, key follow, envelopes,
   oscillators) with all modulation, effects and voice-to-voice variation switched off.
3. `saturn_render.cpp` renders the same tests with the Saturn 16 engine:
   `g++ -std=c++17 -O2 -ISource Source/engine/Synth.cpp tools/voicing/saturn_render.cpp -o saturn_render`
4. `compare.py <reference renders> <saturn renders>` analyses both and prints them side by side;
   `compare_res_xmod.py` does the same for job 15 (resonance law, cross mod, VCO-2 low freq).

Arturia plugins render silence with pedalboard's default 8192-sample block size; the jobs use 256.

## Results against Jup-8 V (December 2026)

Full output: [`results-jup8v.txt`](results-jup8v.txt).

| What | Jup-8 V measurement | Saturn 16 change |
| --- | --- | --- |
| Cutoff knob law | Self-oscillation pitch: 0.3 → 166 Hz, 0.5 → 580 Hz, 0.8 → 4.2 kHz; log2(f) = 1.351c² + 7.798c + 4.943 | Same law; now within about ±1 semitone |
| Resonance structure | 12 dB and 24 dB modes self-oscillate at the same pitch, so feedback always comes from stage 4 | Feedback from stage 4; 12 dB taps stage 2 |
| Resonance law | Feedback k ≈ 1.6 at 0.5, 3.4 at 0.85, self-oscillation at 1.0 | k = 4.25 × res^1.15 |
| Passband vs resonance | Bass drops about 6 dB from res 0 to 0.85 | Input gain (1 + 0.3k) |
| Saturation | Nearly linear at normal levels | Much lighter OTA drive; saturation mainly in the feedback path |
| Key follow | Knob at 100 % ≈ 118 % tracking | Unchanged (already 0–120 %) |
| Attack | Peak reached at the set time; RC curve aimed at 1.5× | Same (was 2.3× too fast) |
| Decay | Exponential, time constant = set time ÷ 8.7 | Same |
| Release | Exponential, time constant = set time ÷ 5.6 | Same |
| Triangle | 2nd harmonic −23 dB | Added |
| Sine | 84 % level, harmonics 2/3 at −34/−30 dB | Same |
| Square | Even harmonics −36 dB (slight asymmetry) | Pulse width 50.5 % |

Second pass (job 15, `compare_res_xmod.py`):

| What | Jup-8 V measurement | Saturn 16 change |
| --- | --- | --- |
| Resonance peak (noise input, 24 dB) | +12 dB at 0.5, +20 dB at 0.75, +26.6 dB at 0.85; self-oscillates from about 0.9 | k = 4.5 × res^0.98; peak now within about 1.5 dB |
| Passband vs resonance | Bass drops 7.5 dB at res 0.5 and 10 dB at 0.92 | Input gain (1 + 0.13k) |
| Cutoff knob law | Re-fitted after the resonance change | Cubic law; self-oscillation pitch within 20 cents from 0.2 to 0.8 |
| VCO-2 LOW FREQ | 7.7 Hz at 8', does not follow the keyboard | Same (was note pitch ÷ 128) |
| Cross mod | Exponential FM: VCO-1 swings ±2.9 st at 0.1, ±14.5 at 0.5, ±28 at 1.0 (measured by tracking VCO-1's pitch with VCO-2 in LOW FREQ) | Depth 30x − 0.9x² semitones; within about 0.3 st |

Open points:

- These are measurements of an emulation. Re-run the jobs on a real Jupiter-8 or MKS-80 (Rev 4)
  when one is available; the rig only needs the job parameters mapped to the hardware's CCs or
  a recording made by hand with the same settings.
- Below about C2, the cross-mod pitch tracker gets unreliable at high depths (it does so for both
  instruments in the same way), so the depth law is fitted at C4.
