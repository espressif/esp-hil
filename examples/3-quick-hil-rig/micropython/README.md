# MicroPython track — Level 3 quick HIL rig

The same color-bar-and-bouncing-ball demo as the ESP-IDF, Rust, and Arduino
tracks, written as a MicroPython script for the ESP32-C3-LCDkit. Validated in
esp-emu; the ball is cyan on this track (white on ESP-IDF/Rust, yellow on
Arduino) so the running firmware is identifiable at a glance.

## Board mapping

| Script | Board | Panel | Chip | Firmware |
|--------|-------|-------|------|----------|
| `esp32-c3-lcdkit/main.py` | ESP32-C3-LCDkit | 1.28" round 240x240 GC9A01 | ESP32-C3 | ESP32_GENERIC_C3 v1.29.0 |

## Why there is no ESP-VoCat variant yet

The VoCat's ST77916 panel is wired for QSPI (four data lines), and
MicroPython's `machine.SPI` is single-line only. An earlier revision of this
README said that made the VoCat impossible from MicroPython. The TinyGo track
disproved that: the panel's QSPI instruction byte `0x02` selects a single-lane
data phase, so a single-line SPI host can drive the panel end to end (see the
TinyGo README). A MicroPython VoCat variant is therefore feasible with the
same framing, but it is not validated yet, so this track ships the C3 script
only. The ESP-IDF, Rust, Arduino, and TinyGo tracks cover the VoCat.

## Toolchain

- **MicroPython** ESP32_GENERIC_C3 firmware, v1.29.0 (prebuilt image from
  micropython.org; the script needs the built-in `framebuf`, `machine`, and
  `math` modules, all present in the generic port).
- **esp-emu** for emulator validation.

## How it works

- `machine.SPI(1)` on the ESP32-C3 is the SPI2 host — the same general-purpose
  peripheral the ESP-IDF track uses. DC (GPIO2) and CS (GPIO7) are manual
  GPIOs; each panel command is one CS transaction.
- The panel init mirrors the hardware-validated ESP-IDF track: SLPOUT, MADCTL
  0xC8, COLMOD 0x55, the `esp_lcd_gc9a01` component's vendor init table,
  INVON, DISPON.
- **Pixel byte order.** `framebuf` stores RGB565 pixels little-endian, but the
  GC9A01 latches pixels MSB-first over SPI. The color constants are therefore
  pre-swapped, so the buffer bytes go out in the order the panel expects and
  no per-pixel swap loop is needed.
- **Band rendering.** A full 240x240 RGB565 frame (115200 bytes) does not fit
  the MicroPython heap on this chip, so the script renders and flushes 24 rows
  at a time — the same band approach the ESP-IDF and VoCat tracks use.
- The ball has no circle primitive in `framebuf`, so it is drawn with
  horizontal scanlines from precomputed spans (the sqrt work happens once).

## Run it

### On real hardware

Paste the script into the REPL. In any serial terminal, enter paste mode
(Ctrl-E in MicroPython's REPL, or the terminal's "paste mode"), paste
`main.py`, and finish the paste (Ctrl-D). The script runs immediately and
prints its markers to the console.

For rig use, put the script on the board's filesystem so it runs at every
boot (then `check-hardware.py` works after a reset):

```bash
ampy --port /dev/cu.usbmodem1101 put esp32-c3-lcdkit/main.py
```

Thonny or WebREPL work equally well. esp-emu does not model the LCD panel, so
colors, orientation, and the pre-swapped byte order need hardware
confirmation on first run.

### In esp-emu

```bash
./run-esp-emu.sh
```

The script downloads the pinned firmware if missing, boots it in esp-emu with
UART0 bridged to TCP, delivers `main.py` through the REPL in paste mode
(`repl_check.py`), and asserts both markers.

## Markers

The script prints the same markers the host-side `check-hardware.py` asserts:

```
BACKLIGHT_ON    — panel initialised, backlight on
MOTION_DRAWN    — first frame rendered and flushed
```

Both are printed via runtime concatenation (`'MOTION_' + 'DRAWN'`). The paste
mode echo of the source must never contain the marker strings, or the REPL
check would false-positive on the echo instead of real output. Do not write
the marker literals in `main.py`, comments included.