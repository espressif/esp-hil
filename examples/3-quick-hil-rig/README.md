# Example 3 — Quick HIL rig: display demo (ESP-IDF, Rust no_std, Arduino, MicroPython, and TinyGo)

This example validates the [Level 3: Quick HIL rig](../../methods/3-quick-hil-rig.md)
method. A small bank of boards stays plugged into one host, and every board is
flashed and checked through the same host-side tooling.

The demo exists in five technology tracks: the ESP-IDF track (raylib, in
[`c/`](c/)) below, a Rust no_std track on
[esp-hal](rust/README.md) in [`rust/`](rust/README.md), an Arduino track in
[`arduino/`](arduino/README.md), a MicroPython track in
[`micropython/`](micropython/README.md), and a TinyGo track in
[`tinygo/`](tinygo/README.md). All five render the same scene and print the
same markers, so the host-side check works for any track. Each track draws
its ball in a different color (white, yellow, cyan, gopher blue) so the running
firmware is identifiable at a glance.

The firmware renders with the [raylib](https://espressif.github.io/idf-extra-components/latest/raylib/index.html)
software renderer: a color bar with a bouncing ball, so the screen is visibly
alive and a stalled render loop is obvious. Each board drives its own panel
directly — there is no BSP and no shared component. The same demo runs on two
different chips and two different panels.

```
BACKLIGHT_ON
I (417) hello_raylib: window ready 240x240
I (606) hello_raylib: first frame drawn: color bar + bouncing ball
MOTION_DRAWN
```

`BACKLIGHT_ON` and `MOTION_DRAWN` are the machine-readable markers the host
checks anchor to.

## Boards

| Board | Directory | Display | Chip | Framebuffer |
|-------|-----------|---------|------|-------------|
| ESP32-C3-LCDkit | [`c/esp32-c3-lcdkit/`](c/esp32-c3-lcdkit/) | 1.28" round, 240x240, GC9A01 | ESP32-C3 (RISC-V, no PSRAM) | RGB332, internal RAM |
| ESP-VoCat | [`c/esp32-s3-vocat/`](c/esp32-s3-vocat/) | 1.85" round, 360x360, ST77916 QSPI | ESP32-S3 (Xtensa, 16MB PSRAM) | RGB565, PSRAM |

The framebuffer format is a per-board decision, and the two boards show why.
The C3 has no PSRAM, so it renders in RGB332 (172.8 KB fits in internal RAM)
and expands each band to RGB565 in the flush callback. The VoCat has 16 MB of
PSRAM, so it renders in RGB565 directly (about 633 KB with the component's
double buffering and depth buffer) and sends bands straight to the panel.

## Layout

Each board directory is a complete, self-contained ESP-IDF project. The board
target is pinned in that project's own `sdkconfig.defaults`, so there is no
shared sdkconfig to switch when you move between boards.

```
3-quick-hil-rig/
├── check-hardware.py        # host-side check: reset every board, assert markers
├── c/
│   ├── esp32-c3-lcdkit/     # complete ESP-IDF project, target pinned here
│   │   ├── main/            # raylib demo + GC9A01 panel driver
│   │   ├── run-esp-emu.sh
│   │   ├── run-wokwi.sh
│   │   └── diagram.json     # Wokwi diagram (C3 only, see limitations)
│   └── esp32-s3-vocat/
│       ├── main/            # raylib demo + ST77916 QSPI panel driver
│       └── run-esp-emu.sh
├── rust/
│   ├── esp32-c3-lcdkit/     # standalone Cargo project, Rust no_std (esp-hal)
│   └── esp32-s3-vocat/      # standalone Cargo project, Rust no_std (esp-hal)
├── arduino/
│   ├── esp32-c3-lcdkit/     # Arduino sketch, ESP32-C3-LCDkit (Arduino_GFX)
│   ├── esp32-s3-vocat/      # Arduino sketch, ESP-VoCat (raw esp_lcd QSPI)
│   └── run-esp-emu.sh       # esp-emu validation for either board (c3|vocat)
├── micropython/
│   ├── esp32-c3-lcdkit/
│   │   ├── main.py          # display script (GC9A01 SPI)
│   │   └── repl_check.py    # paste-mode REPL driver for the esp-emu check
│   └── run-esp-emu.sh       # esp-emu validation
├── tinygo/
│   ├── esp32-c3-lcdkit/     # standalone Go module, display program (GC9A01 SPI)
│   ├── esp32-s3-vocat/      # standalone Go module, display program (ST77916
│   │                        #   over single-line SPI - see the track README)
│   └── run-esp-emu.sh       # esp-emu validation for either board (c3|vocat)
└── tools/
    ├── build.sh             # build one board
    └── flash-all.sh         # build and flash every board through espbrew
```

Each board's `main` pulls the raylib component and its panel driver from the
ESP Component Registry (see each board's `main/idf_component.yml`). There is no
shared code between the boards. The demo logic is duplicated on purpose, so
each board directory stays independently readable.

## Prerequisites

- ESP-IDF v5.5 or later, with the export script sourced.
- `esptool`, which ships with ESP-IDF. It is used for the per-port chip check
  below.
- pyserial, for the real-hardware check: `pip install pyserial`.
- espbrew, optional. You only need it for `tools/flash-all.sh` and for routing
  flashing through a node. `idf.py flash` works without it.

## Build

```bash
./tools/build.sh esp32-c3-lcdkit
./tools/build.sh esp32-s3-vocat
```

## Flash

### With the technology tool

The straightforward path. Build inside the board directory and flash it with
`idf.py`:

```bash
cd c/esp32-c3-lcdkit
idf.py build
idf.py -p /dev/cu.usbmodem1101 flash
```

### Flashing more than one board safely

A rig holds several boards, so `idf.py flash` with no `-p` has no way to know
which board you mean. Be explicit about the port, and confirm which chip really
sits on each port before you flash. `esptool chip-id` connects to a port and
reports the chip without writing to flash:

```bash
esptool --port /dev/cu.usbmodem1101 chip-id   # → ESP32-C3
esptool --port /dev/cu.usbmodem2101 chip-id   # → ESP32-S3
```

Match the chip to the project target, then flash each project to the port its
board lives on:

```bash
idf.py -C c/esp32-c3-lcdkit -p /dev/cu.usbmodem1101 flash
idf.py -C c/esp32-s3-vocat  -p /dev/cu.usbmodem2101 flash
```

USB renumbers ports on a replug, so a port name on its own is not a stable
board identity. The MAC address esptool prints is a stable per-board identity,
and on Linux `by-id` symlinks give the same stability at the device-name level.
The [Level 3 method](../../methods/3-quick-hil-rig.md) covers the full picture.

### With espbrew

espbrew recognises the project from the directory you run it in, so flashing
needs no flags. It finds the build directory, reads `flash_args`, and fills in
the bootloader, partition table, and app with their offsets. It detects the
chip too. You never name an image path.

```bash
cd c/esp32-c3-lcdkit
idf.py build
espbrew flash
```

At this level the two are nearly equal: both flash a board attached to this
machine. espbrew earns its place at higher levels, where boards sit on the
network and `idf.py flash` no longer reaches them. See
[Level 4: Network bench](../../methods/4-network-bench.md).

This covers the ESP-IDF track. espbrew also supports the TinyGo track: a
TinyGo-aware converter writes the single image at 0x0 and infers the chip and
port from the build artifact, so `tinygo flash` stays the native path while
espbrew is a valid unified alternative. The
[flashing-toolchains howto](../../howtos/flashing-toolchains.md) maps every
language to its tool and lists where espbrew does and does not apply.

### Flash the whole rig

`tools/flash-all.sh` builds every board and flashes each one through espbrew,
which is the shortest way to refresh a whole rig:

```bash
./tools/flash-all.sh
```

That flashes boards attached to this machine. To route flashing through an
espbrew node instead, start a standalone node and point the script at it. This
is what a rig host looks like: the boards stay plugged into one machine, and
anyone can flash through the node.

```bash
espbrew cluster --role standalone --port 8080 &
./tools/flash-all.sh --cluster http://localhost:8080
```

Local or routed is decided by `--cluster`, or by `ESPBREW_CLUSTER` if you set
it once. With neither, espbrew flashes a board on the machine you are on.

Give the boards stable identities so the rig keeps referring to the same board
even when USB renumbers the ports. espbrew records these in `espbrew.toml`
next to the node:

```bash
espbrew device add /dev/cu.usbmodem1101 --alias lcdkit --chip esp32c3 \
    --description "ESP32-C3-LCDkit"
espbrew device add /dev/cu.usbmodem2101 --alias vocat --chip esp32s3 \
    --description "ESP-VoCat"
```

For the full `espbrew.toml` format, including stable `by-id` port paths and
power-managed devices, see `espbrew-example.toml` in the espbrew repository.

## Validate

Every board has its own simulator script, and one host-side check covers the
real boards.

| Check | Command | Covers |
|-------|---------|--------|
| esp-emu | `c/<board>/run-esp-emu.sh` | both boards |
| Wokwi | `c/esp32-c3-lcdkit/run-wokwi.sh` | ESP32-C3-LCDkit only |
| Real hardware | `./check-hardware.py` | every connected board |

The ESP-IDF track ships one `run-esp-emu.sh` per board directory. The Rust,
Arduino, MicroPython, and TinyGo tracks each ship one board-parameterized
`run-esp-emu.sh` at the track root, e.g. `tinygo/run-esp-emu.sh vocat`.

The real-hardware check resets each board over the USB-Serial-JTAG lines,
captures the console, and asserts the markers:

```bash
./check-hardware.py              # every connected board
./check-hardware.py --port /dev/cu.usbmodem1101
```

## Validation matrix

| Board | Real hardware (`check-hardware.py`) | esp-emu (`run-esp-emu.sh`) | Wokwi (`run-wokwi.sh`) |
|-------|:-----------------------------------:|:--------------------------:|:----------------------:|
| ESP32-C3-LCDkit | ✅ | ✅ | ✅ |
| ESP-VoCat | ✅ | ✅ | ⚠️ |

## Limitations

- **Wokwi has no ESP-VoCat board definition.** The `esp-vocat` board exists in
  the Wokwi board catalog, but the simulator does not resolve it as a diagram
  part, so the VoCat is validated on real hardware and in esp-emu only.
- **The LCD is not emulated.** Neither simulator models the panel. The firmware
  brings the panel up over SPI or QSPI and prints `BACKLIGHT_ON` before the
  render loop starts, so a simulator can boot the firmware and assert the
  console marker, but it cannot show a pixel. Seeing the color bar and the ball
  needs a real board.
- **No power control.** espbrew can switch the power of boards behind a
  power-controllable USB hub. This example does not use it, so the rig has no
  way to recover a board that has hung at the power level.
- **The MicroPython track covers the ESP32-C3-LCDkit only.** There is no
  ESP-VoCat variant for MicroPython. This is not a technical barrier: the
  single-lane SPI framing that drives the VoCat's QSPI-wired ST77916 panel was
  proven by the TinyGo track, and MicroPython's `machine.SPI` is single-line
  too. The variant simply has not been built or validated on hardware yet, so
  it is not shipped. The ESP-IDF, Rust, Arduino, and TinyGo tracks cover the
  VoCat.

## What this validates

- A board bank can be built, flashed, and checked from one host without
  switching board configurations. Each board directory pins its own target.
- The same demo runs on two chips and two panels, with the framebuffer format
  as the per-board decision: RGB332 in internal RAM on the C3, RGB565 in PSRAM
  on the VoCat.
- A board can be flashed by its own technology tool or by espbrew, and both
  work from the same directory with no extra configuration.
- With more than one board attached, naming the port and confirming the chip
  behind it keeps flashing aimed at the right board.
- The same assertion pattern works per board and across the whole rig.

## Rust no_std variant

The same rig and demo in Rust no_std on esp-hal lives in
[`rust/`](rust/README.md): one standalone Cargo project per board, the same
`BACKLIGHT_ON` / `MOTION_DRAWN` markers, and the same multi-board flashing
discipline. It is build-validated with `cargo build --release` on both
targets; see its README for toolchains, flashing, and the one hardware detail
to confirm on first flash (VoCat panel orientation).

## Arduino variant

The same rig and demo as Arduino sketches lives in
[`arduino/`](arduino/README.md): one sketch per board, the same
`BACKLIGHT_ON` / `MOTION_DRAWN` markers, and the same emulator validation
flow. The C3 sketch uses the Arduino_GFX library; the VoCat sketch drives the
ST77916 QSPI panel directly via `esp_lcd_panel_io_spi` (the Arduino core ships
the esp_lcd infrastructure but not the ST77916 panel component). Both are
esp-emu validated, and both were flashed to real hardware through espbrew and
passed `check-hardware.py`. See its README for toolchain, build
and flash commands, and the VoCat display-rendering caveat.

## MicroPython and TinyGo variants

The same rig and demo as an interpreted script and a compiled program live in
[`micropython/`](micropython/README.md) and [`tinygo/`](tinygo/README.md).
Both follow the same `<language>/<board-name>/` layout as the other tracks.
MicroPython covers the ESP32-C3-LCDkit only, in
[`micropython/esp32-c3-lcdkit/`](micropython/esp32-c3-lcdkit/). TinyGo covers
both boards, in [`tinygo/esp32-c3-lcdkit/`](tinygo/esp32-c3-lcdkit/) and
[`tinygo/esp32-s3-vocat/`](tinygo/esp32-s3-vocat/). The ball is cyan on
MicroPython and TinyGo-gopher blue on TinyGo. Both are esp-emu validated. See
their READMEs for the heap/band-rendering notes (MicroPython) and the manual
CS/DC notes (TinyGo).

The TinyGo track drives the VoCat's QSPI-wired ST77916 panel over single-line
SPI: the panel's QSPI instruction byte `0x02` selects a single-lane data phase,
so a single-line SPI host drives the panel end to end. The TinyGo README
documents this in detail. The variant ships as
[`tinygo/esp32-s3-vocat/`](tinygo/esp32-s3-vocat/) and is validated on real
hardware. The MicroPython track covers the C3 only.

## Next steps

1. Add a health-check firmware so an unhealthy board can be quarantined.
2. Drive the rig from a test runner that fans out over every board at once.
3. Route flashing through an espbrew node to turn the desk into a rig.