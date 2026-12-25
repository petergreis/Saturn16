# Saturn 16 master board: design notes (rev A, provisional)

The master board sits behind the front panel. It carries the Teensy 4.1 that runs the master
firmware ([`firmware/master_teensy`](../../firmware/master_teensy), [`firmware/core`](../../firmware/core)):
- MIDI in and out
- patch storage
- voice assignment, the LFOs and the arpeggiator
- the voice bus to the eight voice cards

It is a small digital board. The audio summing and the noise source are not on it: they belong
on the output board, next to the audio jacks.

**Status:** the schematic passes KiCad's electrical rules check with no violations (KiCad 10.0.9),
and its pins match the firmware (`firmware/master_teensy/src/board.h`,
checked automatically against the netlist). Nothing has been built yet.

## Sheets

| Sheet | Contents |
| --- | --- |
| Teensy and power | Teensy 4.1 on sockets, +5 V input, COMPU-TUNE button, USB notes |
| MIDI | MIDI In (optocoupler), Out and Thru (3.3 V MIDI drivers) |
| Voice bus and panel | Backplane drivers, reply line, backplane ribbon, front-panel ribbon |

## MIDI

The circuits follow the MIDI 1.0 electrical specification for 3.3 V devices. The DIN sockets are
panel-mount, wired to 3-pin headers (header pin 1 = DIN pin 4, pin 2 = DIN pin 5, pin 3 = DIN pin 2).

| Port | Circuit |
| --- | --- |
| **In** | DIN 4 → 220 Ω → H11L1 LED → DIN 5, with a 1N4148 reversed across the LED. The H11L1 runs from 3.3 V; its open-collector output (1k pull-up) goes to the Teensy's RX1 (pin 0). The shield (pin 2) is not connected, so the input stays isolated from the rack ground. |
| **Out** | Teensy TX1 (pin 1) → 74LVC2G125 → 10 Ω → DIN 5; DIN 4 → 33 Ω → +3.3 V; DIN 2 to ground. |
| **Thru** | The H11L1 output → the second 74LVC2G125 gate → same resistors as Out. This is a hardware copy of MIDI In, with no firmware delay. |

**USB device:** the Teensy's own micro-USB. Use a panel-mount extension to the rear panel. With the
`USB_MIDI_SERIAL` build it appears as a class-compliant MIDI device.

**USB host:** the Teensy 4.1's 5-pin host header, with PJRC's USB host cable to a front-panel USB-A
socket. The Teensy switches and current-limits the 5 V for it. The firmware (USBHost_t36) accepts
MIDI keyboards and controllers, including through a hub.

All three inputs (DIN, USB device, USB host) feed the same MIDI handling in the firmware.

## Voice bus

| Signal | Teensy pin | Path |
| --- | --- | --- |
| SCK | 13 | 74AHC244 → 33 Ω → backplane |
| MOSI | 11 | 74AHC244 → 33 Ω → backplane |
| CS0–CS7 | 2, 3, 4, 5, 6, 9, 10, 14 | 10k pull-ups (no card selected while the Teensy boots) → 74AHC244 → 33 Ω → backplane |
| REPLY | 7 (RX2) | 1k pull-up for the cards' open-drain buffers, 100 Ω into RX2 |

The 74AHC244 buffers run from 3.3 V and drive the long backplane lines, so the Teensy's pins
don't have to. The 33 Ω series resistors damp reflections at 8 MHz.

**Backplane ribbon (2 × 10 IDC):**
- Pin 1: GND, 2: SCK, 3: GND, 4: MOSI, 5: GND, 6: REPLY
- Pins 7–14: CS0–CS7
- Pins 15, 16: GND; 17, 18: +5 V in; 19, 20: GND

**Front panel ribbon (2 × 10 IDC), for phase 3:**
- Pin 1: +5 V, 2: +3.3 V, 3–4: GND
- Pins 5–6: I2C (pins 18, 19, with 4.7k pull-ups)
- Pins 7–10: SPI1 for a display (MOSI1 26, SCK1 27, MISO1 39, CS1 38)
- Pins 11–17: seven GPIO (pins 24, 25, 28–32)
- Pin 18: COMPU-TUNE (pin 22)
- Pins 19–20: GND

## Power

+5 V arrives on the backplane ribbon and feeds the Teensy's VIN through an SS14 Schottky diode.
Everything else on the board runs from the Teensy's 3.3 V regulator. Total draw is about 150 mA,
mostly the Teensy.

**Cut the VUSB–VIN pad** on the bottom of the Teensy. Otherwise a connected computer and the
rack's supply are tied together, and the rack would feed 5 V back into the computer's USB port.

## Check before ordering

1. Front-panel connector pins, once the panel design (phase 3) chooses its display and encoders.
2. Rear-panel layout for the MIDI sockets and the USB extension.
3. An optional clock input for the arpeggiator (in the spec). It isn't drawn yet; the firmware
   follows MIDI clock instead.
