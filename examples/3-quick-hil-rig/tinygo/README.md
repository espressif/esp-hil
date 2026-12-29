# TinyGo track — Level 3 quick HIL rig

The same color-bar-and-bouncing-ball demo as the ESP-IDF, Rust, Arduino, and
MicroPython tracks, written in TinyGo for both rig boards. Validated in esp-emu
and on real hardware; the ball is TinyGo-gopher blue `#abc3d6` on this track
(white on ESP-IDF/Rust, yellow on Arduino, cyan on MicroPython) so the running
firmware is identifiable at a glance.

## Board mapping

| Program | Board | Panel | Chip | Target |
|---------|-------|-------|------|--------|
| `esp32-c3-lcdkit/main.go` | ESP32-C3-LCDkit | 1.28" round 240x240 GC9A01 | ESP32-C3 | `esp32c3-generic` |
| `esp32-s3-vocat/main.go` | ESP-VoCat | 1.85" round 360x360 ST77916 QSPI | ESP32-S3 | `esp32s3-generic` |

Each board directory is a standalone Go module with its own `go.mod`, matching
the per-board project layout of the C and Rust tracks. Build and flash from
inside the board directory.

## ESP-VoCat: single-line SPI over a QSPI panel

An earlier revision of this README claimed the VoCat could not be driven from
TinyGo, because its ST77916 panel is wired for QSPI (four data lines) while
TinyGo's `machine.SPI` is single-line. That limitation is wrong — disproved on
hardware (2026-12-29) with a working color-bar-and-ball picture on the
ESP32-S3-VoCat, and shipped as `esp32-s3-vocat/`.

The catch is in the ST77916 datasheet (§8.8.5, "Quad-SPI Interface"). The QSPI
*instruction byte* selects the lane count of the data phase, and every
transaction is framed the same way, `[instruction][0x00][command][0x00][params
or pixels]`, with CSX held low for the whole transaction:

| instruction | lanes | data |
|-------------|-------|------|
| `0x02` | 1-lane | on SDA0 only |
| `0xA2` | 2-lane | interleaved on SDA0/SDA1 |
| `0x32` | 4-lane | quad pixel write (what the ESP-IDF/Arduino tracks use) |

Every track's init sequence already uses the `0x02` single-lane framing for
commands and parameters, and the datasheet's "QSPI RGB565" table documents a
single-lane pixel write (`0x02` + RAMWR + plain MSB-first RGB565 on SDA0). So
TinyGo's single-line `machine.SPI` drives the VoCat panel end to end — no quad
mode and no raw register-level driver required.

The VoCat program uses SPI0 (FSPI, the hardware SPI2 the ESP-IDF track also
calls `SPI2_HOST`) at 40 MHz, mode 0, MSB-first. SCK is GPIO18, MOSI is GPIO46
(DATA0), CS is a manual GPIO14, RST is GPIO47 (active high: high 10 ms, low
120 ms), backlight GPIO44, LCD_EN GPIO9 (active low). DC (GPIO45) is unused —
the cmd-32 framing encodes command vs data. The init sequence is the
hardware-validated 184-entry ST77916 table from the Arduino track, and MADCTL
is `0x00`: this track writes bands top-to-bottom, the opposite vertical order
to the ESP-IDF raylib flush, which uses `0x80`.

## Toolchain

- **TinyGo** 0.45+ (`brew install tinygo` or the installer from tinygo.org).
- **esp-emu** for emulator validation.

## How it works

### ESP32-C3-LCDkit

- `machine.SPI2` on the ESP32-C3 is the general-purpose SPI host — the same
  peripheral the ESP-IDF track uses. 40 MHz, mode 0, MOSI on GPIO0, SCK on
  GPIO1.
- TinyGo's `machine.SPI` chunks transfers at 64 bytes and would toggle a
  hardware CS per chunk, so CS (GPIO7) and DC (GPIO2) are manual GPIOs and
  each panel command is wrapped in one CS transaction (`CS: machine.NoPin` in
  the SPI config).
- The panel init mirrors the hardware-validated ESP-IDF track: SWRESET, SLPOUT,
  COLMOD 0x55, the `esp_lcd_gc9a01` component's vendor init table, INVON,
  DISPON, then MADCTL **last**. On this kit the GC9A01's MADCTL axes behave
  swapped versus the datasheet convention, so the confirmed value is `0x48`
  (MY set, MX clear, BGR set), not the conventional `0xC8`.
- Pixels are written high-byte-first into the band buffer — the byte order
  the GC9A01 latches over SPI — so no swap step is needed.

### ESP32-S3-VoCat

- See the single-line SPI section above for the panel framing. On the S3,
  TinyGo's `machine.SPI` is full-duplex, so every transmit also passes a
  scratch buffer to drain the RX FIFO.
- Pixels are written MSB-first RGB565, same as the ESP-IDF track's swap-free
  QSPI path.
- Band rendering: 24 rows at a time, the same approach the C3 program and the
  ESP-IDF track use. The ball is drawn with scanlines from precomputed spans
  (the sqrt work happens once).

## Run it

### In esp-emu

```bash
./run-esp-emu.sh c3
./run-esp-emu.sh vocat
```

Builds the named board's firmware from inside its board directory, boots it in
esp-emu with the USB-Serial-JTAG console (TinyGo prints there by default),
exits on the motion marker, and asserts both markers. esp-emu does not model
the LCD panel, so colors, orientation, and the byte order need hardware
confirmation on first run.

### On real hardware

From inside the board directory:

```bash
# ESP32-C3-LCDkit
cd esp32-c3-lcdkit
tinygo flash -target esp32c3-generic -port /dev/cu.usbmodem1101

# ESP32-S3-VoCat
cd esp32-s3-vocat
tinygo flash -target esp32s3-generic -port /dev/cu.usbmodem2101
```

Both were bench-validated 2026-12-29: the flash completes, the board boots,
and `check-hardware.py` asserts both markers. Add `-monitor` to watch the
console output live.

Note that TinyGo ESP32 apps are single images flashed at offset 0x0 and
loaded directly by the ROM — there is no second-stage bootloader or partition
table in the picture. That is why `tinygo flash` is the supported path here,
and why espbrew cannot flash this firmware yet (its ELF conversion assumes
the ESP-IDF split layout; feedback filed with the espbrew developer).

## Markers

Both programs print the same markers the host-side `check-hardware.py`
asserts:

```
BACKLIGHT_ON    — panel initialised, backlight on
MOTION_DRAWN    — first frame rendered and flushed
```