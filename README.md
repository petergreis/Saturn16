# Saturn 16

A 16-voice, two-part analog-style polysynth plugin modelled on the architecture of the
Roland Jupiter-8. It is the software twin of the Saturn 16 rack hardware project: the voice
engine in `Source/engine` is plain C++ with no JUCE dependency, so the same voice-assignment
and envelope code can later run on the hardware's master and voice-card microcontrollers.

Status: **early scaffold (v0.1)**. The engine plays, the editor is JUCE's generic slider panel.

## Voice architecture

Per voice, following the Jupiter-8 signal path:

- **VCO-1:** triangle, saw, pulse, square; 16'/8'/4'/2'; Cross Mod (exponential FM from VCO-2)
- **VCO-2:** sine, saw, pulse, noise; 16'/8'/4'/2'; fine tune; low-frequency mode; hard sync to VCO-1
- **VCO modulator:** LFO and ENV-1 to pitch (VCO-1, both, or VCO-2); PWM from LFO, manual or ENV-1
- **Mixer** → **non-resonant HPF** → **IR3109-style resonant LPF** (12 or 24 dB/oct, ENV-1/ENV-2 mod, LFO mod, key follow 0–120 %)
- **VCA** on ENV-2, LFO tremolo 0–3, velocity
- **Two ADSRs** with key follow; ENV-1 polarity switch
- **LFO** per part: triangle, saw, square, random; rate and delay

Global: Whole (16 voices), Dual (8 + 8 layered) and Split modes, analog drift, pitch bend,
mod wheel vibrato, sustain pedal.

## Layout

```
Source/engine/   JUCE-free voice engine (Patch, Dsp, Synth)
Source/          JUCE plugin wrapper and parameter table
tests/           render_test: renders a WAV with the engine alone
.github/         CI that builds macOS, Windows and Linux
```

## Building

Requires CMake 3.22+ and a C++17 compiler. JUCE 9 is downloaded automatically.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Plugins land in `build/Saturn16_artefacts/`. On macOS you get VST3, AU and a standalone app
(universal arm64 + x86_64); on Windows and Linux, VST3 and standalone.

- **macOS:** Xcode command-line tools. To use the Xcode IDE: `cmake -B build -G Xcode`.
- **Windows:** Visual Studio 2022 (Community is fine).
- **Linux:** see the `apt-get` list in `.github/workflows/build.yml`.

Optional CLAP build (via clap-juce-extensions, not yet verified against JUCE 9):
`cmake -B build -DSATURN16_CLAP=ON`

Engine-only test, no JUCE needed:

```
cmake -B build -DSATURN16_BUILD_PLUGIN=OFF && cmake --build build
./build/render_test demo.wav
```

## Roadmap

1. Voice the IR3109 filter model against recordings; add 2x oversampling
2. Arpeggiator (up, down, up/down, random; range 1–4; MIDI clock)
3. Custom editor in the Saturn 16 panel layout, patch and performance memories
4. Unison, portamento, aftertouch routing
5. Shared bus protocol with the hardware voice cards

"Jupiter" is a Roland trademark; Saturn 16 is an independent project and is not affiliated with Roland.
