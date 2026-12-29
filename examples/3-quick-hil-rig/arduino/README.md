# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0

# Arduino track — Level 3 quick HIL rig

The same color-bar-and-bouncing-ball demo as the ESP-IDF and Rust tracks,
written as Arduino sketches. Both boards are validated in esp-emu and were
flashed to real hardware through espbrew (2026-12-29).

## Board mapping

| Sketch | Board | Panel | Chip | Display driver |
|--------|-------|-------|------|----------------|
| `esp32-c3-lcdkit/` | ESP32-C3-LCDkit | 1.28" round 240x240 GC9A01 | ESP32-C3 | Arduino_GFX (GC9A01) |
| `esp32-s3-vocat/` | ESP-VoCat | 1.85" round 360x360 ST77916 QSPI | ESP32-S3 | Raw esp_lcd_panel_io_spi |

## Toolchain

- **arduino-cli** 1.x with the `esp32:esp32` core (3.3.x).
- **Arduino_GFX** library 1.7.0+ (`GFX Library for Arduino` in Library
  Manager). Required only for the C3 sketch.
- **esp-emu** for emulator validation.

Install the GFX library:

```bash
arduino-cli lib install "GFX Library for Arduino"
```

## Build

### ESP32-C3-LCDkit

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc" \
    --output-dir esp32-c3-lcdkit/build esp32-c3-lcdkit
```

### ESP-VoCat

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,CDCOnBoot=cdc" \
    --output-dir esp32-s3-vocat/build esp32-s3-vocat
```

`CDCOnBoot=cdc` maps `Serial` to the USB-Serial-JTAG peripheral (HWCDC),
the same console the rig reads markers from. `PSRAM=opi` enables octal PSRAM
on the VoCat (the band buffer fits in internal RAM, but the FQBN matches the
board's actual configuration).

## Validate in esp-emu

```bash
./run-esp-emu.sh c3
./run-esp-emu.sh vocat
```

Each run compiles the sketch, boots it in esp-emu, and asserts that both
`BACKLIGHT_ON` and `MOTION_DRAWN` appear in the console output.

## Flash to real hardware

espbrew flashes the Arduino build artifacts in multi-image mode: the
bootloader, partition table, and app each go to their own offset. Run it from
the sketch directory, naming the chip and the port:

```bash
cd esp32-c3-lcdkit
espbrew flash \
    --bootloader build/esp32-c3-lcdkit.ino.bootloader.bin \
    --partitions build/esp32-c3-lcdkit.ino.partitions.bin \
    --app build/esp32-c3-lcdkit.ino.bin \
    --chip esp32c3 --port /dev/cu.usbmodem1101
```

The VoCat uses the same form with `--chip esp32s3`, `--port
/dev/cu.usbmodem2101`, and the `esp32-s3-vocat` images. Note the app image is
named `<sketch>.ino.bin`, not `.ino.app.bin`. USB renumbers ports on a
replug, so check the current port names first with `espbrew devices`.

Then verify the board from the example root:

```bash
python3 ../check-hardware.py --port /dev/cu.usbmodem1101
```

Both sketches were flashed this way and passed on real hardware
(2026-12-29): `check-hardware.py` asserted `BACKLIGHT_ON` and
`MOTION_DRAWN` on both boards.

## VoCat display rendering — confirmed on hardware

esp-emu validates boot and serial markers only. The ST77916 QSPI display path
(colors, orientation, pixel byte order) was confirmed on real hardware
2026-12-29: the rendered scene is stable and correct. The sketch mirrors the
hardware-validated ESP-IDF track:

- MADCTL 0x80 (MY=1, MX=0) — confirmed upright on hardware.
- Color inversion via INVON (0x21) in the init sequence.
- Pixels byte-swapped (`__builtin_bswap16`) for MSB-first QSPI latching,
  matching the ESP-IDF track's `swap_bytes = true`.
- Active-high reset (RST high 10 ms → low 120 ms).
- VoCat's exact `disp_init_data` sequence (~150 entries) sent verbatim.

## Known issue: C3 ball flicker

On the C3-LCDkit the ball flickers: its section appears to be overdrawn by
the background and then drawn again. The GC9A01 path here is direct-mode (no
frame buffer), so every frame pushes all 8 bars plus the ball over SPI while
the panel keeps scanning out GRAM. The bar redraw at the top of each frame
covers the previous ball position before the panel has scanned it out, which
reads as flicker. The VoCat sketch does not flicker because it renders into a
band buffer and flushes whole bands. A C3 fix would be sprite-style updates:
draw the bars once, then per frame repaint only the ball's bounding box
(erase it with the bar color underneath, draw the ball) instead of the full
frame.

## Markers

Both sketches print the same markers the host-side `check-hardware.py`
asserts:

```
BACKLIGHT_ON    — panel initialised, backlight on
MOTION_DRAWN    — first frame rendered and flushed
```