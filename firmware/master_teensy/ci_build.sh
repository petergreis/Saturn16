#!/usr/bin/env bash
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
# Builds the Teensy 4.1 master firmware with the stock arm-none-eabi toolchain and the
# Teensy core / libraries from GitHub, for CI (no Teensyduino or PlatformIO needed).
# For flashing at home, use PlatformIO or the Arduino IDE (see firmware/README.md).
# Usage: ci_build.sh <work folder>
set -euo pipefail
WORK="${1:-/tmp/teensy}"
HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$WORK/obj"
cd "$WORK"
[ -d cores ] || git clone -q --depth 1 https://github.com/PaulStoffregen/cores.git
[ -d SPI ]   || git clone -q --depth 1 https://github.com/PaulStoffregen/SPI.git
[ -d SD ]    || git clone -q --depth 1 https://github.com/PaulStoffregen/SD.git
[ -d SdFat ] || git clone -q --depth 1 https://github.com/PaulStoffregen/SdFat.git
[ -d USBHost_t36 ] || git clone -q --depth 1 https://github.com/PaulStoffregen/USBHost_t36.git
[ -d EEPROM ] || git clone -q --depth 1 https://github.com/PaulStoffregen/EEPROM.git

TC="$WORK/cores/teensy4"
CPU="-mcpu=cortex-m7 -mfloat-abi=hard -mfpu=fpv5-d16 -mthumb"
DEFS="-D__IMXRT1062__ -DTEENSYDUINO=159 -DARDUINO=10813 -DARDUINO_TEENSY41 -DF_CPU=600000000 -DUSB_MIDI_SERIAL -DLAYOUT_US_ENGLISH"
INC="-I$TC -I$WORK/SPI -I$WORK/SD/src -I$WORK/SdFat/src -I$WORK/USBHost_t36 -I$WORK/EEPROM"
COMMON="$CPU -O2 -ffunction-sections -fdata-sections $DEFS $INC"
CXX="arm-none-eabi-g++ -std=gnu++17 -fno-exceptions -fno-rtti $COMMON"

n=0
for f in "$TC"/*.c;  do arm-none-eabi-gcc $COMMON -c "$f" -o "obj/c_$(basename "$f").o"; n=$((n+1)); done
for f in "$TC"/*.S;  do arm-none-eabi-gcc $COMMON -c "$f" -o "obj/s_$(basename "$f").o"; done
for f in "$TC"/*.cpp "$WORK/SPI/SPI.cpp" "$WORK"/SD/src/*.cpp $(find "$WORK/SdFat/src" -name '*.cpp') "$WORK"/USBHost_t36/*.cpp; do
    $CXX -fpermissive -w -c "$f" -o "obj/l_$(echo "$f" | tr '/' '_').o"; n=$((n+1))
done
echo "compiled $n core and library files"

# Our sources: warnings on (the Teensy headers count as system headers)
APP="arm-none-eabi-g++ -std=gnu++17 -fno-exceptions -fno-rtti $CPU -O2 -ffunction-sections -fdata-sections $DEFS"
APP="$APP -isystem $TC -isystem $WORK/SPI -isystem $WORK/SD/src -isystem $WORK/SdFat/src -isystem $WORK/USBHost_t36 -isystem $WORK/EEPROM -Wall -Wextra"
$APP -c "$HERE/src/main.cpp"  -o obj/app_main.o
$APP -c "$HERE/src/unity.cpp" -o obj/app_unity.o

arm-none-eabi-gcc $CPU -O2 --specs=nano.specs -Wl,--gc-sections,--relax -T"$TC/imxrt1062_t41.ld" \
    -o saturn16_master.elf obj/*.o -lm -lstdc++_nano 2>&1 | grep -v "LOAD segment with RWX" || true
arm-none-eabi-size saturn16_master.elf
arm-none-eabi-objcopy -O ihex -R .eeprom saturn16_master.elf saturn16_master.hex
echo "wrote $WORK/saturn16_master.hex"
