# Level 2 — Single-board HIL

**One devkit on your desk, real silicon, a fast test loop.** The smallest
genuine Hardware-in-the-Loop setup: a host machine flashes firmware to a board
over USB and reads its results back over serial.

## When this level is right for you

- You have **one ESP32 devkit** connected to the machine running your tests.
- You are developing or validating **drivers and peripherals** that need real
  silicon (radio, ADC, timing, real I/O).
- You run tests **locally and interactively**, or in a single-runner CI job.

**Move up to Level 3 when:** you need more than one board, power cycling,
reset-from-host control, or unattended/repeated runs.

## What you need

- An ESP32 devkit with a **USB port** (USB-Serial-JTAG on most modern chips,
  or an external USB-UART bridge on older ones).
- A host with:
  - The ESP-IDF toolchain (for ESP-IDF firmware), or the Rust toolchain +
    `probe-rs` (for Rust firmware).
  - **pytest-embedded** (ESP-IDF path) or **embedded-test + probe-rs** (Rust
    path).
- A USB cable (data, not charge-only).

## Setup

### Connection

Connect the board by its **USB-Serial-JTAG** port where available (ESP32-S3,
C3, C6, H2, P4, etc.). On chips without it (original ESP32, S2, C2), use an
external USB-UART bridge on UART0, or a JTAG probe.

> ⚠️ Read [uart-handling-traps.md](../howtos/uart-handling-traps.md) before
> your first run. Console selection and baud rate are the two things that
> break most first-time HIL setups.

### ESP-IDF path (pytest-embedded)

```sh
# Install CI/test dependencies
./install.sh --enable-ci

# Run a target test app against the connected board
pytest --embedded-services esp,idf --target esp32c3 path/to/test_app
```

pytest-embedded flashes the app, opens the serial console, triggers test
cases, and evaluates results. It auto-discovers the board by trying serial
ports.

### Rust path (embedded-test + probe-rs)

```sh
# Scaffold a project with embedded-test (probe-rs)
cargo generate --git https://github.com/esp-rs/esp-generate  # select embedded-test

# Run tests on the connected device
cargo test
```

Tests are `#[test]` functions that run **on the target**; `probe-rs` flashes
and coordinates with the host. The device must be reachable via USB-Serial-JTAG
or a JTAG probe.

## Common traps at this level

1. **Wrong console.** If firmware prints to UART0 but you open the
   USB-Serial-JTAG port (or vice versa), you see nothing. See the UART traps
   howto.
2. **Baud mismatch.** The ROM bootloader talks at a high baud during flashing;
   your application usually prints at 115200. Mixing them up yields garbage.
3. **Charge-only USB cable.** The board powers but no data appears.
4. **Port naming drift.** `/dev/ttyUSB0` / `/dev/ttyACM0` can change between
   replugs. Use stable `by-id` paths for anything automated.
5. **Reset behavior.** Some boards reset into the bootloader on DTR/RTS
   toggling; others don't. Know your board's reset circuit.

## What you gain

- A real hardware test loop: flash → run → observe → assert.
- Tests written in the **same harness** as Level 1, so they carry over.
- Confidence that firmware works on actual silicon.

## Validated example

→ [examples/2-single-board-hil](../examples/2-single-board-hil/) — a Wi-Fi
scan firmware for the ESP32-C3, run on a real ESP32-C3-LCD-Kit board, esp-emu,
and Wokwi. The host script resets the board over the serial lines, captures
the console, and asserts the scan output — the radio stimulus differs per
environment, the assertion pattern does not. See the
[example README](../examples/2-single-board-hil/README.md) for the run
instructions.

## Next

→ [Level 3: Quick HIL rig](3-quick-hil-rig.md) — add power control, multiple
boards, and health gating for unattended regression.