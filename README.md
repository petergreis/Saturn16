# Saturn 16

[![Build](https://github.com/petergreis/Saturn16/actions/workflows/build.yml/badge.svg)](https://github.com/petergreis/Saturn16/actions/workflows/build.yml)

Saturn 16 is a 16-voice, two-part polyphonic synthesizer plugin built around the voice
architecture of the Roland Jupiter-8. It runs as VST3, AU and a standalone app on macOS,
and as VST3 and standalone on Windows and Linux.

![The Saturn 16 panel](docs/images/panel.png)

It is the software twin of the **Saturn 16 rack**, a planned 16-voice analog hardware synth.
The sound engine is plain C++ with no framework dependency, and the same voice-assignment,
envelope and patch code runs in the hardware firmware for the Teensy 4.1 master and the
RP2350 voice cards (see [firmware/README.md](firmware/README.md)).

> **Status: v0.3, in development.** Playable, with the full rack panel, arpeggiator, unison,
> patch memories, MIDI learn, Jupiter-8 patch import and 2x oversampling. The filter,
> envelopes and oscillators are voiced against Arturia Jup-8 V, an emulation, not yet against
> a real Jupiter-8 or MKS-80. The plugin has had little testing in DAWs so far, and the
> hardware firmware has only run in simulation, since the circuit boards don't exist yet.

## Trying it out

You don't need a DAW. Build it (see below) and open the standalone app:

```sh
open "build/Saturn16_artefacts/Release/Standalone/Saturn 16.app"
```

- Play the on-screen keyboard with the mouse, or click it and use your computer keys
  (A W S E D F T G Y H U J K play C4 to C5).
- Choose your audio output, or a MIDI keyboard, under **Options → Audio/MIDI Settings**.
- **PANEL UPPER / LOWER** chooses which part the sound controls edit. Set **KEY MODE** to
  Dual or Split to hear both parts, or Unison for one big stacked voice.
- Step through patches with **< >** under the display, or open **BROWSE** for the patch library:
  type to search, double-click (or Enter) to load into the current part, and rename or delete
  your own patches (deleted patches go to the Trash). **SAVE** stores the current part as a
  user patch; **LOAD PERF / SAVE PERF** store everything (both parts and all global settings).
- **Jupiter-8 patches**: in BROWSE, click **IMPORT .SYX** (or drop files onto the list) to load
  a patch dump from a real Jupiter-8 fitted with the Encore Electronics JP8MK MIDI kit. Each of
  the 128 patches becomes a user patch named after the file (`My Bank 001` ... `My Bank 128`);
  importing the same file again replaces them. The JP-8 does not store names. Effects of the
  sliders follow the Jupiter-8 specification ranges, so treat imported sounds as a close start
  rather than a bit-exact copy. A sample bank is in `tests/data`.
- Turn on the arpeggiator with **ARPEGGIO ON**, then hold a chord.
- **MIDI LEARN** (under KEY MODE): click a control, then move a knob on your controller. Learned
  controls show their CC number; right-click one to clear it, or use **CLEAR ALL**. Sound controls
  follow the PANEL UPPER / LOWER switch, so one knob edits whichever part you are working on.
  Mappings are saved with your project and as the default for new instances
  (`MIDI Map.xml` in the user folder).

## Features

**Per voice** (follows the Jupiter-8 signal path)

| Section | What it does |
| --- | --- |
| VCO-1 | Triangle, saw, pulse, square · 16' / 8' / 4' / 2' · Cross Mod (exponential FM from VCO-2) |
| VCO-2 | Sine, saw, pulse, noise · 16' / 8' / 4' / 2' · fine tune · low-frequency mode (about 7.7 Hz at 8', off the keyboard) · hard sync to VCO-1 |
| VCO modulator | LFO and ENV-1 to pitch, routed to VCO-1, VCO-2 or both · PWM from LFO, manual or ENV-1 |
| Mixer | Crossfade between VCO-1 and VCO-2 |
| HPF | Non-resonant high-pass filter |
| VCF | IR3109-style resonant low-pass, 12 or 24 dB/oct · ENV-1 or ENV-2 mod · LFO mod · key follow 0–120 % |
| VCA | Driven by ENV-2 · LFO tremolo 0–3 · velocity |
| Envelopes | Two RC-style ADSRs with key follow · ENV-1 polarity switch |
| LFO | One per part · triangle, saw, square, random · rate 0.05–40 Hz · delay 0–4 s |

**Performance**

- 16 voices with rotating voice assignment and voice stealing
- Key modes: **Whole** (16 voices, Upper patch), **Dual** (8 + 8 layered), **Split** (8 + 8, adjustable
  split point) and **Unison** (2–16 stacked voices, detune, last-note priority)
- **Portamento** (0–2 s)
- **Arpeggiator:** up, down, up/down, random; 1–4 octaves; hold; clock from its own rate
  (1–20 Hz), the host tempo (1/4 to 1/32, triplets) or incoming MIDI clock. In Split mode it plays
  the Lower part, as on the Jupiter-8
- **Expression:** velocity to VCF and VCA; aftertouch (channel or polyphonic) to VCF, VCA and vibrato
- Pitch bend (±2 semitones), mod wheel vibrato, sustain pedal
- Analog drift: per-voice detune and slow pitch wander
- **HQ mode:** the voices run at twice the sample rate and are filtered back down, which reduces
  aliasing on bright, high notes

**Memories**

- 12 factory patches, plus user patches you save from the panel
- Patch library browser with search, rename and delete
- Import of Jupiter-8 patch dumps (Encore JP8MK .syx)
- MIDI learn for every panel control
- Performances: whole-instrument snapshots saved as files
- Patches appear as programs in your DAW; all settings are saved with your project
- User files live in `~/Library/Application Support/Saturn 16/` (macOS),
  `%APPDATA%/Saturn 16/` (Windows) or `~/.config/Saturn 16/` (Linux)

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
| `SATURN16_BUILD_TESTS` | `ON` | Build `render_test`, `protocol_test` and `firmware_test` |
| `SATURN16_SNAPSHOT` | `OFF` | Build the developer tools `ui_snapshot` (renders the panel to a PNG) and `plugin_smoke` (plugin-level test) |
| `SATURN16_CLAP` | `OFF` | Also build a CLAP plugin via clap-juce-extensions (not yet verified with JUCE 9) |

### Tests

- `render_test` plays chords through every key mode, unison with glide and the arpeggiator, and
  writes a WAV file. It fails on silence, invalid samples or stuck voices.
- `protocol_test` checks the hardware bus protocol: round trips, CRC errors, resync, and that
  the engine's voice events arrive as bus messages.
- `firmware_test` runs the hardware firmware, the master and all 8 voice cards, on your computer
  with simulated VCOs: parameters, notes, key modes, the LFO, autotune, bus errors, the patch bank
  and bus load. Pass it `"tests/data/Jup-8 Bank Encore.syx"` to include the Jupiter-8 import.
- `plugin_smoke` (with `-DSATURN16_SNAPSHOT=ON`) checks patches, user patch and performance files,
  Jupiter-8 import, MIDI learn, that the firmware's parameter ranges match the plugin's, and audio
  from the full plugin.

The engine tests need no JUCE:

```sh
cmake -B build-engine -DSATURN16_BUILD_PLUGIN=OFF
cmake --build build-engine
./build-engine/render_test demo.wav
./build-engine/protocol_test
./build-engine/firmware_test "tests/data/Jup-8 Bank Encore.syx"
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
  engine/              Framework-free voice engine (shared with the hardware firmware)
    Patch.h            One part's settings, modelled on the Jupiter-8 panel
    Dsp.h              Oscillator core, IR3109-style filter, envelopes, decimator
    Arpeggiator.h      Arpeggiator with internal, host and MIDI clock
    Synth.h / .cpp     Voices, voice assignment, key modes, unison, glide, oversampling;
                       control-only mode for the hardware master
    VoiceMath.h        Pitch, envelope and cross-mod helpers shared with the voice cards
  protocol/
    VoiceBus.h         Master-to-voice-card bus protocol (see docs/voice-bus-protocol.md)
  ui/
    Theme.h            Colours, fonts and control drawing
    RackPanel.*        The rack-mount front panel
  Parameters.h         Parameter tables and conversion to engine patches
  PresetManager.*      Factory and user patches, performances
  EncoreJP8.h          Jupiter-8 patch decoder (Encore JP8MK .syx)
  PluginProcessor.*    JUCE plugin wrapper: parameters, MIDI, transport, state
  PluginEditor.*       Hosts and scales the panel
tests/                 render_test, protocol_test, plugin_smoke, ui_snapshot; data/ sample bank
hardware/voice-card/   Voice card schematics (KiCad), generator, SPICE checks
hardware/master-board/ Master board schematics (KiCad)
hardware/output-board/ Output board schematics (KiCad), SPICE check
hardware/backplane/    Backplane schematics (KiCad)
hardware/front-panel/  4U front and rear panels (DXF), chassis fit model (SolidCraft)
hardware/common/       Shared schematic generator code and checks
firmware/              Hardware firmware (see firmware/README.md)
  core/                Board-independent logic: master controller, voice card, autotune
  card_rp2350/         Voice card board layer (Pico SDK)
  master_teensy/       Master board layer (Teensy 4.1, Arduino / PlatformIO)
  sim/                 Master + 8 cards + simulated VCOs, run as firmware_test
tools/voicing/         Measurement rig used to voice the engine against Jup-8 V
docs/                  Hardware bus protocol, firmware architecture
.github/workflows/     CI: builds and tests macOS, Windows and Linux, and builds both firmwares
```

Sound parameters exist once per part, with an id prefix of `u_` (Upper) or `l_` (Lower), for
example `u_vcfCutoff`. Performance parameters (key mode, arpeggiator, unison, expression and so
on) have no prefix; see `kGlobalParams` in `Source/Parameters.h`.

## Roadmap

| # | Item | Status |
| --- | --- | --- |
| 1 | 2× oversampling; refined IR3109 filter model | Done |
| 2 | Arpeggiator with internal, host and MIDI clock | Done |
| 3 | Rack-mount panel | Done |
| 4 | Patch and performance memories | Done: factory and user patches, performance files, DAW programs |
| 5 | Unison, portamento, velocity and aftertouch routing | Done |
| 6 | Hardware bus protocol | Done, including the card reply line (shared UART); used by the firmware |

Also done:

- **Voicing** against Arturia Jup-8 V with an automated measurement rig
  ([`tools/voicing`](tools/voicing/README.md)): filter cutoff law, resonance, key follow,
  envelopes, oscillator waveforms, cross mod and VCO-2 low-frequency mode. Self-oscillation pitch
  is within 20 cents and the resonance peak within about 1.5 dB of the reference.
- **Jupiter-8 patch import** from Encore JP8MK .syx dumps
- **MIDI learn** for every panel control
- **Voice card schematics** (KiCad, rev A, provisional): two voices with AS3340, AS3109 and
  AS2164, a Pico 2, three AD5676R DACs; CV scaling checked in SPICE
  ([hardware/voice-card](hardware/voice-card/README.md)); passes KiCad's rules check
- **Master board schematic** (KiCad, rev A): Teensy 4.1, MIDI In/Out/Thru, USB device and
  host, backplane drivers, front-panel connector ([hardware/master-board](hardware/master-board/README.md));
  passes KiCad's rules check
- **Output board schematic** (KiCad, rev A): part buses to six impedance-balanced outputs
  (Mix, Upper, Lower), noise source; bus converters checked in SPICE
  ([hardware/output-board](hardware/output-board/README.md)); passes KiCad's rules check
- **Backplane schematic** (KiCad, rev A): eight voice-card slots and a service slot, power entry
  with resettable fuses, ribbons to the master and output boards. A check in CI compares all
  four boards pin by pin ([hardware/backplane](hardware/backplane/README.md)); passes KiCad's
  rules check
- **Front panel and chassis** (rev A): 19-inch 4U front panel with display, 8 soft encoders,
  section and memory buttons; rear panel; card cage, boards and PSU placed in a 300 mm chassis
  and checked for collisions. DXFs and the SolidCraft model come from one layout file
  ([hardware/front-panel](hardware/front-panel/README.md))
- **Hardware firmware** for the Teensy 4.1 master and the RP2350 voice cards: same engine and
  protocol as the plugin, 10 kHz CVs, autotune, SD patch bank, MIDI and USB MIDI.
  Builds for both boards in CI and runs as a full-system simulation
  ([architecture](docs/firmware-architecture.md), [build and flash](firmware/README.md))

Next up:

- Breadboard one voice and confirm the voice-card schematic (see
  [hardware/voice-card/DESIGN.md](hardware/voice-card/DESIGN.md)), then lay out the PCB
- Front-panel electronics: the panel PCB (display, encoders, buttons, LEDs) on the master
  board's panel connector
- Re-run the voicing jobs against a real Jupiter-8 or MKS-80 when one is available

## Releases

Every push builds the plugins, firmware and hardware files in CI. Pushing a version tag also
publishes them as a GitHub release:

1. Set the version in `CMakeLists.txt` (`project(Saturn16 VERSION x.y.z ...)`) and commit.
2. Tag and push: `git tag vx.y.z && git push origin vx.y.z`.

The release gets the macOS, Windows and Linux plugin packages, the voice-card (.uf2) and master
(.hex) firmware, a zip of the schematics, BOMs and panel DXFs, and SHA256SUMS.txt. A tag with a
suffix (`v0.4.0-beta1`) is marked as a pre-release. The release job stops if the tag doesn't
match the version in `CMakeLists.txt`.

The macOS build of a release is signed with a Developer ID and notarised
([tools/release](tools/release/macos_sign_notarize.sh)) in a separate job that uses the
`Signing environment` environment and its secrets `MACOS_CERT_P12`, `MACOS_CERT_PASSWORD`, `MACOS_TEAM_ID`, `ASC_KEY_P8`, `ASC_KEY_ID` and
`ASC_ISSUER_ID`. If signing fails, nothing is published. To
test signing without a release, start the Build workflow by hand (Actions → Build → Run
workflow). Installation notes: [docs/INSTALL.md](docs/INSTALL.md).

## Notes

This repository uses **SHA-256 object IDs**. Use a recent version of Git, and keep
`actions/checkout` at v6 or later in CI.

Saturn 16 is an independent project and is not affiliated with or endorsed by Roland
Corporation. "Jupiter-8" is a trademark of Roland Corporation and is used here only to
describe the design influence.

## Licence

Copyright (C) 2026 freethinker AG.

Saturn 16 is free software: you can redistribute it and/or modify it under the terms of the
GNU Affero General Public License as published by the Free Software Foundation, either version 3
of the License, or (at your option) any later version. This covers everything in this repository:
the plugin, the firmware, the hardware design files and the tools.

It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the
implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See [LICENSE](LICENSE)
for the full text.

In plain terms: anyone may use Saturn 16 for free, including to make and sell music. Anyone who
distributes a modified version must publish its source under the same licence.

Saturn 16 is built with [JUCE](https://juce.com), used under the AGPLv3, and the VST3 SDK (MIT
licence). "Jupiter-8" is a trademark of Roland Corporation, which is not affiliated with this
project.

