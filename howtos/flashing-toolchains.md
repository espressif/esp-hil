# Howto — Flashing toolchains across languages (and where espbrew fits)

A HIL rig rarely stays in one language. The Level 3 rig example spans five
technology tracks, ESP-IDF (C), Rust no_std, TinyGo, Arduino, and MicroPython,
and each one brings its own build and flash toolchain. This howto maps every
language to its native tool, then explains where **espbrew** fits as a unified
alternative and where it does not.

This page helps when you have more than one language in the rig and need to
decide which tool flashes which track.

## Each language's native tool

The native tool is the straightforward, correct path for a single board.

| Language | Build | Flash (native tool) | Flash layout |
|----------|-------|---------------------|--------------|
| **ESP-IDF (C)** | `idf.py build` | `idf.py -p PORT flash` | bootloader + partition table + app, each at its own offset (from `flash_args`) |
| **Rust no_std (esp-hal)** | `cargo build --release` | `cargo run --release` (espflash runner) or `espflash flash` | standalone app image; espflash handles the reset into download mode |
| **TinyGo** | `tinygo build -target TARGET` | `tinygo flash -target TARGET -port PORT` | **single image at 0x0**, loaded directly by the ROM, no bootloader and no partition table |
| **Arduino** | `arduino-cli compile --fqbn …` | `arduino-cli upload` (or espbrew) | build artifacts already in ESP-IDF layout (bootloader + partition table + app) |
| **MicroPython** | none, interpreted | upload the script over the REPL (paste mode, `mpy-tool`, `ampy`) | runs on top of the MicroPython firmware already on the board, so there is no compile or flash step |

Two things drive the rest of this page.

First, the **flash layout differs per language**. ESP-IDF, Arduino, and (in
part) Rust produce the familiar split layout, a bootloader at 0x0, a partition
table at 0x8000, and an app at 0x10000. TinyGo produces a *single* image at 0x0.
MicroPython is not flashed at all.

Second, **the native tool knows its own layout**. `idf.py`, `espflash`,
`tinygo flash`, and `arduino-cli` each flash their language's layout correctly.
A generic tool has to account for each layout, which is why espbrew ships a
dedicated converter per layout family — including a TinyGo-aware one, below.

## espbrew as a unified alternative

espbrew recognises the project from the directory you run it in and flashes it
with no arguments. It is the shortest way to refresh a whole rig, and it earns
its place at Level 4 (network bench), where `idf.py flash` no longer reaches the
boards because they sit on a remote node's USB ports.

espbrew's support depends on whether the language's flash layout matches what
espbrew's conversion assumes. It covers every compiled track in this rig,
TinyGo included.

| Track | espbrew | Why |
|-------|:-------:|-----|
| ESP-IDF | ✅ | Reads `flash_args` and flashes bootloader + partition table + app at their real offsets. |
| Arduino | ✅ | Build artifacts are already in ESP-IDF layout, flashed in multi-image mode (name `--chip` and `--port`). |
| Rust | ✅ | Detected as `rust-esp` and flashed as partition table + app at the partition offset, preserving the existing bootloader. Name the flash size the target's bootloader was built with via `--fs` (or `flash_size` in `espbrew.toml`, or the project's sdkconfig) so the generated partition table fits it. The esp-hil Rust track uses `espflash` locally. |
| TinyGo | ✅ | A TinyGo-aware converter writes the single image at 0x0 (byte-identical to `tinygo build`), and the chip + port are inferred from the build artifact. See below. |
| MicroPython | n/a | A script uploaded over the REPL is not a flash job. |

espbrew validates ESP-IDF-format images before flashing: header sanity and
checksum. A corrupt artifact is rejected on the spot, naming the file, instead
of being written and leaving a board that boot-loops. `--verify-images` relaxes
this (`warn` logs and flashes anyway, `off` skips).

### espbrew and TinyGo

A TinyGo ESP32 app is a **single image flashed at 0x0 and loaded directly by the
ROM**, with no second-stage bootloader and no partition table. `tinygo flash`
does exactly that:

```
Flash begin: 5169 bytes at 0x00000000 (1 compressed blocks)
```

espbrew's flash model is otherwise the ESP-IDF split layout (bootloader at 0x0,
partition table at 0x8000, app at 0x10000). To handle TinyGo correctly, espbrew
ships a **TinyGo-aware converter** that replicates TinyGo's own image builder:
it writes the single image at 0x0, byte-identical to `tinygo build -o out.bin`.
Every path (bare `espbrew flash`, an explicit `.bin` or `.elf`, multi-image,
local or cluster) flashes the single image at 0x0.

espbrew also reads the chip and the right port from the build artifact, so a
bare `espbrew flash` in a TinyGo board directory infers the chip (for example
`esp32s3` from an `esp32s3-generic` build) and selects the matching port on a
multi-board rig instead of grabbing the first one.

Verified on the Level 3 rig: bare, explicit `.bin`, and explicit `.elf` flashes
on the ESP32-C3-LCDkit and a bare flash on the ESP32-S3-VoCat all flash at 0x0
and boot; `check-hardware.py` passes on both. `tinygo flash` remains the native
path and is always correct; espbrew is a valid unified alternative for TinyGo.

### Choosing the port and chip on a multi-board rig

A rig holds several ESP devices, so it helps to be sure the flash lands on the
board you mean. espbrew now infers the chip from the project's build artifact
and selects the matching port — a bare `espbrew flash` in an `esp32s3-generic`
directory picks the S3's port on a two-board rig, not the first one. Being
explicit remains the clearest habit:

```bash
espbrew flash --port /dev/cu.usbmodem2101 --chip esp32s3
```

You can confirm which chip sits on each port without writing to flash.

```bash
esptool --port /dev/cu.usbmodem1101 chip-id   # → ESP32-C3
esptool --port /dev/cu.usbmodem2101 chip-id   # → ESP32-S3
```

USB renumbers ports on a replug, so give boards stable identities (MAC address,
`by-id` symlinks, or espbrew `espbrew.toml` aliases) rather than trusting a port
name. The [Level 3 method](../methods/3-quick-hil-rig.md) covers the full
picture.

## Which tool to use

- **One board, one language** reaches for the native tool. It is the simplest
  and always correct.
- **A whole rig of ESP-IDF or Arduino boards** is shortest to refresh with
  espbrew.
- **A TinyGo board** takes `tinygo flash` (the native path) or espbrew — both
  write the single image at 0x0, and espbrew infers the chip and port.
- **A network bench (Level 4)** routes flashing to the node that owns the ports
  through espbrew, TinyGo included. The
  [Level 4 method](../methods/4-network-bench.md) carries the validated
  per-technology workflow.
- **Recovery from a bad flash** comes back to the native tool (`esptool`,
  `espflash`, `tinygo flash`). Keep it reachable even when espbrew is the daily
  driver.

## See also

- [flashing-protocols.md](flashing-protocols.md) — the protocols underneath
  (UART download, USB-Serial-JTAG, JTAG/probe-rs, network, OTA).
- [Level 3: Quick HIL rig](../methods/3-quick-hil-rig.md) — the multi-board rig
  this howto supports.
- [Level 4: Network bench](../methods/4-network-bench.md) — where espbrew's
  node routing matters.