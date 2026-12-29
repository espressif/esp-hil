# Rust no_std variant — same rig, same demo

The [main example](../README.md) runs the rig on ESP-IDF with the raylib
component. This directory holds the same Level 3 demo in **Rust no_std** on
[esp-hal](https://github.com/esp-rs/esp-hal):
color bars with a bouncing ball on each board's round panel, and the same
machine-readable markers (`BACKLIGHT_ON`, `MOTION_DRAWN`) so
`check-hardware.py` works unchanged.

```
rust/
├── esp32-c3-lcdkit/   # ESP32-C3-LCDkit: GC9A01 over SPI, mipidsi
└── esp32-s3-vocat/    # ESP-VoCat: ST77916 over QSPI, esp-vocat board crate
```

Each directory is a standalone Cargo project (empty `[workspace]`, pinned
toolchain in `rust-toolchain.toml`). The demo logic is deliberately small:
draw the scene into a framebuffer, flush it, pace at ~30 fps. On the C3 the
framebuffer is a heap allocation in internal RAM (115 KiB, RGB565); on the
VoCat it is the controller framebuffer in octal PSRAM, and only the rows that
changed are streamed over QSPI.

## Toolchains

| Board | Toolchain | Extra |
|-------|-----------|-------|
| ESP32-C3-LCDkit | `stable` + `rust-src` component | `riscv32imc-unknown-none-elf` target (pinned) |
| ESP-VoCat | `esp` toolchain (esp-rs fork) | Xtensa GCC in `PATH` (e.g. from the Espressif tools or `espup`); `xtensa-esp32s3-none-elf` target via `build-std` |

`rustup show` in each directory confirms the pinned toolchain.

## Build

```bash
cd esp32-c3-lcdkit && cargo build --release
cd ../esp32-s3-vocat && cargo build --release
```

The release artifacts are ELF binaries under
`target/<target-triple>/release/`. No flashing happens at build time.

## Flash (when hardware is free)

Both projects configure `espflash` as the Cargo runner, so a single board on
the desk is:

```bash
cargo run --release            # C3 directory
cargo run --release            # VoCat directory
```

With the whole rig attached, name the port — the same multi-board discipline
as the [ESP-IDF example](../README.md#flashing-more-than-one-board-safely):

```bash
espflash flash --chip esp32c3 --port /dev/cu.usbmodem1101 target/riscv32imc-unknown-none-elf/release/hil-rig-c3-lcdkit
espflash flash --chip esp32s3 --port /dev/cu.usbmodem2101 --partition-table partitions.csv --flash-mode dio --flash-freq 80mhz target/xtensa-esp32s3-none-elf/release/hil-rig-s3-vocat
```

`espbrew flash` also recognises these projects from `.cargo/config.toml`
(it detects the Rust target triple), but with more than one board attached
pass the port explicitly there too.

## Notes

- **VoCat orientation (confirmed on hardware).** The `esp-vocat` board crate
  initialises the ST77916 with `MADCTL 0x00`. The ESP-IDF version of this
  example needed the MY mirror (`0x80`) for an upright image on the test
  board, so the Rust example sends `MADCTL 0x80` after init (see the comment
  in `src/main.rs`). Confirmed upright on the test VoCat (2026-12-29). If
  your board shows the scene upside down, drop that line.
- **Ball rendering.** The ball is drawn as a white circle with a black rim
  (a slightly larger black circle underneath), matching the ESP-IDF/raylib
  track — legible on every color bar, and the rim marks the ball's boundary.
- **Status.** Build-validated with `cargo build --release` on both targets,
  run on esp-emu (both boards reach `BACKLIGHT_ON` and `MOTION_DRAWN` — the
  emulated SPI/QSPI flush carries the first frame), and flashed + run on both
  real boards through espbrew; panel orientation confirmed on hardware.
  Wokwi validation is pending (the C3 firmware boots under Wokwi but goes
  silent before the first marker; under investigation).
- **Console.** Both projects print to USB-Serial-JTAG (`esp-println`,
  `jtag-serial` on the VoCat, where UART0 drives the green LED).