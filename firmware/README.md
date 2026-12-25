# Saturn 16 hardware firmware

Firmware for the Saturn 16 rack: the master board (Teensy 4.1) and the eight voice cards
(RP2350). How it fits together: [`docs/firmware-architecture.md`](../docs/firmware-architecture.md).
The bus between them: [`docs/voice-bus-protocol.md`](../docs/voice-bus-protocol.md).

## Try it without hardware

`firmware_test` runs the master and all 8 cards on your computer, with simulated VCOs. It is
built with the rest of the project:

```sh
cmake -B build && cmake --build build --target firmware_test
build/firmware_test "tests/data/Jup-8 Bank Encore.syx"
```

It checks parameter transfer, notes and voice assignment, Dual mode, the LFO, autotune,
bus error recovery, the patch bank (including a Jupiter-8 bank sent as SysEx) and bus load.

## Voice card (RP2350)

Needs the [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk) 2.x and the ARM GCC
toolchain (`arm-none-eabi-gcc`).

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S firmware/card_rp2350 -B build-card -DPICO_BOARD=pico2
cmake --build build-card
```

Flash `build-card/saturn16_card.uf2` by holding BOOTSEL while powering the card and copying the
file to the drive that appears, or load the `.elf` with a debug probe. The same firmware goes on
every card; each reads its number from the slot pins. Pins: `firmware/card_rp2350/board.h`.

A Pico 2 board is enough to start on the bus and the master link: without VCOs on the counter
inputs it answers pings and reports "no signal" when tuned. Note that on the Pico 2 board, GPIO
23, 24, 25 and 29 are wired to the board's own circuits (power supply mode, USB sense, LED,
VSYS sense); `board.h` uses them for the card's switches and one counter input, so leave those
unconnected or change the pins for breadboard tests.

## Master (Teensy 4.1)

**PlatformIO** (recommended):

```sh
cd firmware/master_teensy
pio run -t upload
```

**Arduino IDE with Teensyduino:** open `firmware/master_teensy/src/main.cpp` as a sketch (rename
the `src` folder to `master_teensy` and `main.cpp` to `master_teensy.ino`), set USB Type to
"Serial + MIDI" and upload. `unity.cpp` pulls in the shared sources.

`master_teensy/ci_build.sh` builds the master without either tool (for CI); its `.hex` can be
loaded with the Teensy Loader. Pins: `firmware/master_teensy/src/board.h`.

MIDI comes in on DIN (Serial1), the Teensy's USB port (from a computer) and its USB host port
(a keyboard plugged into the rack, using the USBHost_t36 library that comes with Teensyduino).

The master tunes all cards at power-up. A button from pin 22 to ground starts a tune again
(COMPU-TUNE). Patches live in `PATCHES.S16` on the built-in SD card.
