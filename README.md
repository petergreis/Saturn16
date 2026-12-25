# Saturn 16

[![Build](https://github.com/petergreis/Saturn16/actions/workflows/build.yml/badge.svg)](https://github.com/petergreis/Saturn16/actions/workflows/build.yml)

Saturn 16 is a 16-voice, two-part polyphonic synthesizer plugin built around the voice
architecture of the Roland Jupiter-8. It runs as VST3, AU and a standalone app on macOS,
and as VST3 and standalone on Windows and Linux.

It is the software twin of the **Saturn 16 rack**, a planned 16-voice analog hardware synth.
The sound engine is plain C++ with no framework dependency, so the same voice-assignment,
envelope and patch code can later run on the hardware's microcontrollers.

> **Status: v0.1, early development.** The engine plays and every parameter is automatable.
> The editor is a functional parameter view with an on-screen keyboard; the real Saturn 16
> panel and the filter voicing are still to come.

## Trying it out

You don't need a DAW. Build it (see below) and open the standalone app:

```sh
open "build/Saturn16_artefacts/Release/Standalone/Saturn 16.app"
```

- Play the on-screen keyboard with the mouse, or click it and use your computer keys
  (A W S E D F T G Y H U J K play C4 to C5).
- Choose your audio output, or a MIDI keyboard, under **Options → Audio/MIDI Settings**.
- Edit sounds on the **Upper**, **Lower** and **Global** tabs. Set **Key Mode** to Dual or
  Split on the Global tab to hear both parts.

## Features

**Per voice** (follows the Jupiter-8 signal path)

| Section | What it does |
| --- | --- |
| VCO-1 | Triangle, saw, pulse, square · 16' / 8' / 4' / 2' · Cross Mod (exponential FM from VCO-2) |
| VCO-2 | Sine, saw, pulse, noise · 16' / 8' / 4' / 2' · fine tune · low-frequency mode · hard sync to VCO-1 |
| VCO modulator | LFO and ENV-1 to pitch, routed to VCO-1, VCO-2 or both · PWM from LFO, manual or ENV-1 |
| Mixer | Crossfade between VCO-1 and VCO-2 |
| HPF | Non-resonant high-pass filter |
| VCF | IR3109-style resonant low-pass, 12 or 24 dB/oct · ENV-1 or ENV-2 mod · LFO mod · key follow 0–120 % |
| VCA | Driven by ENV-2 · LFO tremolo 0–3 · velocity |
| Envelopes | Two RC-style ADSRs with key follow · ENV-1 polarity switch |
| LFO | One per part · triangle, saw, square, random · rate 0.05–40 Hz · delay 0–4 s |

**Global**

- 16 voices with rotating voice assignment and voice stealing
- Key modes: **Whole** (16 voices, Upper patch), **Dual** (8 + 8 layered) and **Split** (8 + 8, adjustable split point)
- Analog drift: per-voice detune and slow pitch wander
- Pitch bend (±2 semitones), mod wheel vibrato, sustain pedal
- All parameters automatable; settings saved with your DAW project

## Building

You need **CMake 3.22 or newer** and a **C++17 compiler**. JUCE 9 is downloaded
automatically the first time you configure.

### macOS

Requires Xcode (or the Xcode command-line tools) and CMake (`brew install cmake ninja`).

Quickest route, with Ninja:

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
open "build/Saturn16_artefacts/Release/Standalone/Saturn 16.app"
```

To work in the Xcode IDE instead:

```sh
cmake -B build -G Xcode
open build/Saturn16.xcodeproj
```

The macOS build is a universal binary (Apple Silicon and Intel).

### Windows

Requires Visual Studio 2022 or newer (Community edition is fine) with the C++ workload.

```sh
cmake -B build
cmake --build build --config Release
```

### Linux

Install the dependencies (Ubuntu/Debian):

```sh
sudo apt-get install build-essential cmake ninja-build libasound2-dev libjack-jackd2-dev \
  libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev \
  libxext-dev libxinerama-dev libxi-dev libxrandr-dev libxrender-dev libglu1-mesa-dev mesa-common-dev
```

Then:

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Where the plugins end up

Builds go to `build/Saturn16_artefacts/Release/` (or `build/Saturn16_artefacts/` with
some generators). Copy them to your plugin folder to use them in a DAW:

| Format | macOS | Windows | Linux |
| --- | --- | --- | --- |
| VST3 | `~/Library/Audio/Plug-Ins/VST3/` | `C:\Program Files\Common Files\VST3\` | `~/.vst3/` |
| AU | `~/Library/Audio/Plug-Ins/Components/` | — | — |

### Build options

| Option | Default | Effect |
| --- | --- | --- |
| `SATURN16_BUILD_PLUGIN` | `ON` | Build the JUCE plugin. Turn off to build the engine alone, without downloading JUCE |
| `SATURN16_BUILD_TESTS` | `ON` | Build `render_test` |
| `SATURN16_CLAP` | `OFF` | Also build a CLAP plugin via clap-juce-extensions (not yet verified with JUCE 9) |

### Engine test

`render_test` plays chords through all three key modes and writes a WAV file. It fails
if the output is silent or contains invalid samples. It needs no JUCE:

```sh
cmake -B build-engine -DSATURN16_BUILD_PLUGIN=OFF
cmake --build build-engine
./build-engine/render_test demo.wav
```

## Troubleshooting

**`No CMAKE_C_COMPILER could be found` while configuring juceaide (macOS, Xcode generator).**
CMake could not use the selected Xcode. Try these in order, deleting `build/` before each retry:

1. Point the tools at Xcode: `sudo xcode-select -s /Applications/Xcode.app/Contents/Developer`
2. Accept the licence and finish setup: `sudo xcodebuild -license accept && xcodebuild -runFirstLaunch`
3. Update CMake (`brew upgrade cmake`): older versions may not recognise a newer Xcode
4. Use the Ninja generator instead (see above), which only needs a working `clang`

**macOS says the plugin or app is damaged or from an unidentified developer.**
Local builds are unsigned. Right-click the app and choose Open, or remove the quarantine
flag: `xattr -dr com.apple.quarantine "<path to plugin>"`.

## Project layout

```
Source/
  engine/              Framework-free voice engine (shared with the hardware later)
    Patch.h            One part's settings, modelled on the Jupiter-8 panel
    Dsp.h              Oscillator core, IR3109-style filter, envelopes, helpers
    Synth.h / .cpp     Voices, voice assignment, key modes, LFOs
  Parameters.h         Plugin parameter table and conversion to engine patches
  PluginProcessor.*    JUCE plugin wrapper: parameters, MIDI, state
tests/
  render_test.cpp      Engine-only WAV render test
.github/workflows/     CI: builds and tests macOS, Windows and Linux on every push
```

Parameters exist once per part, with an id prefix of `u_` (Upper) or `l_` (Lower), for
example `u_vcfCutoff`. Global parameters are `keyMode`, `splitPoint`, `drift` and `volume`.

## Roadmap

1. Voice the IR3109 filter model against recordings; add 2× oversampling
2. Arpeggiator: up, down, up/down, random; range 1–4 octaves; MIDI clock sync
3. Custom editor in the Saturn 16 panel layout
4. Patch and performance memories, preset browser
5. Unison, portamento, aftertouch routing
6. Shared protocol with the Saturn 16 hardware voice cards

## Notes

This repository uses **SHA-256 object IDs**. Use a recent version of Git, and keep
`actions/checkout` at v6 or later in CI.

Saturn 16 is an independent project and is not affiliated with or endorsed by Roland
Corporation. "Jupiter-8" is a trademark of Roland Corporation and is used here only to
describe the design influence.
