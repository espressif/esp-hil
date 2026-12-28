# Level 1 — Simulation-first

**Run ESP32 firmware without a board.** Catch logic, driver, and UI bugs in a
simulator or emulator before any hardware exists — and keep a fast smoke-test
gate in CI.

## When this level is right for you

- You have **no devkit yet**, or the board is not connected to a machine you
  control.
- You want **CI to verify that firmware builds and boots** on every change.
- You are developing **peripheral logic, state machines, or UI** that does not
  depend on analog/radio timing.
- You want a **fast inner loop** (seconds, not minutes) before touching
  hardware.

**Move up to Level 2 when:** a test needs real silicon — actual radio
behavior, analog sampling, precise timing, or a peripheral the simulator does
not model.

## What you need

- A built firmware image (merged flash binary works best).
- One of:
  - **esp-emu** — Espressif's official ESP32-series emulator. Runs the *same*
    image you would flash: real ROM + bootloader + your application. Emulates
    the chip (not a framework), so ESP-IDF, Arduino, and Rust firmware run
    unchanged where peripherals are modeled. Wi-Fi, BLE, 802.15.4, Ethernet,
    and common peripherals are supported on most chips.
  - **Wokwi** — a browser/cloud simulator with CI integration, a CLI, and
    agent skills. Good for interactive work and cloud CI.
- A test harness. The recommended one is **pytest-embedded**, which has
  simulation services for both:
  - `pytest-embedded-espemu` — runs target tests on esp-emu, no hardware.
  - `pytest-embedded-wokwi` — runs target tests on Wokwi.

## Setup

### esp-emu (local, fast)

```sh
# Build a merged image
idf.py set-target esp32c3 && idf.py build && idf.py merge-bin

# Run it
esp-emu --chip esp32c3 --firmware build/merged-flash.bin
```

esp-emu gives the firmware a console, a Wi-Fi network, Bluetooth, and the
peripherals it expects. See the esp-emu guides for the supported-peripheral
matrix per chip.

### pytest-embedded on esp-emu (automated)

```sh
pytest --embedded-services idf,espemu --target esp32c3 --app-path build/
```

This runs the same Unity/pytest target tests you would run on real hardware,
but against the emulator. It auto-generates a merged binary and supports Unity
test menus.

### Wokwi (cloud / CI)

Use the Wokwi CLI or `idf.py wokwi` to run and check a build without a devkit.
Wokwi also publishes agent skills (heap/leak checks, UI regression, panic
debugging) that work with or without its MCP server.

## Common traps at this level

1. **Simulation is not the real thing.** The emulator models the chip, not
   your board's analog behavior, radio propagation, or power rails. A test
   that only passes in sim has proven logic, not hardware integration.
2. **Peripheral coverage varies by chip.** Check the emulator's support
   matrix before assuming a peripheral works.
3. **Timing differences.** Emulated timing is not real timing; races and
   interrupt-latency bugs may not reproduce.
4. **Don't let sim replace the hardware gate.** Keep at least one real-board
   test (Level 2) so simulation drift is caught.

## What you gain

- A fast, hardware-free inner loop and CI smoke gate.
- Confidence that firmware builds, boots, and behaves logically.
- A test suite that **transfers unchanged** to real hardware later (same
  pytest-embedded harness) — this is the key to a smooth Level 1 → 2 move.

## Validated example

→ [examples/1-simulation-hello-world](../examples/1-simulation-hello-world/) —
the same *hello world* program in C, Rust, TinyGo, Arduino, and MicroPython, run on real
ESP32-C3 hardware, esp-emu, and Wokwi, with scripts that assert the console
output. Run it locally, or watch the per-language
[CI workflows](../examples/1-simulation-hello-world/README.md#ci) validate it
on every change.

## Next

→ [Level 2: Single-board HIL](2-single-board-hil.md) — add one real devkit and
run the *same* tests on silicon.