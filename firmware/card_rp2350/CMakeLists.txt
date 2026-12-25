# Saturn 16 voice card firmware (RP2350). Needs the Raspberry Pi Pico SDK 2.x:
#   export PICO_SDK_PATH=/path/to/pico-sdk
#   cmake -B build -DPICO_BOARD=pico2 && cmake --build build
# The result is build/saturn16_card.uf2 (drag onto the card in BOOTSEL mode) or .elf for a debug probe.
cmake_minimum_required(VERSION 3.22)

include(pico_sdk_import.cmake)
project(saturn16_card C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
pico_sdk_init()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

add_executable(saturn16_card
    main.cpp
    ${ROOT}/firmware/core/VoiceCard.cpp
    ${ROOT}/firmware/core/Autotune.cpp)

pico_generate_pio_header(saturn16_card ${CMAKE_CURRENT_SOURCE_DIR}/period.pio)

target_compile_options(saturn16_card PRIVATE -Wall -Wextra -Wno-psabi -fno-exceptions)
target_link_libraries(saturn16_card
    pico_stdlib pico_multicore pico_flash
    hardware_clocks hardware_dma hardware_flash hardware_pio hardware_spi hardware_uart)

pico_set_program_name(saturn16_card "Saturn 16 voice card")
pico_enable_stdio_usb(saturn16_card 0)
pico_enable_stdio_uart(saturn16_card 0)
pico_add_extra_outputs(saturn16_card)
