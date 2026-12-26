# Installing Saturn 16

## macOS (11 or later, Apple silicon and Intel)

Copy the plugins to your user plugin folders:

| File | Folder |
| --- | --- |
| `Saturn 16.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| `Saturn 16.component` (Audio Unit) | `~/Library/Audio/Plug-Ins/Components/` |
| `Saturn 16.app` (standalone) | `/Applications/` or anywhere |

The builds are not signed or notarised, so macOS blocks them at first. After copying, run this
once in Terminal:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Saturn 16.vst3" \
  ~/Library/Audio/Plug-Ins/Components/"Saturn 16.component" /Applications/"Saturn 16.app"
```

Logic Pro and GarageBand only rescan Audio Units after a restart; if Saturn 16 doesn't appear,
run `killall -9 AudioComponentRegistrar` and restart the host.

## Windows (10 or later, 64-bit)

Copy `Saturn 16.vst3` to `C:\Program Files\Common Files\VST3\`. `Saturn 16.exe` is the
standalone version and runs from anywhere. Windows SmartScreen may warn about an unsigned app:
choose **More info**, then **Run anyway**.

## Linux (x86-64)

Copy `Saturn 16.vst3` to `~/.vst3/`. `Saturn 16` is the standalone version; it needs ALSA or
JACK.

## Hardware firmware

- **Voice cards (RP2350 / Pico 2):** hold BOOTSEL while plugging in USB, then copy
  `saturn16-card-<version>.uf2` to the RP2350 drive.
- **Master (Teensy 4.1):** open `saturn16-master-<version>.hex` in the Teensy Loader and press
  the program button.

See `firmware/README.md` in the repository for details.
