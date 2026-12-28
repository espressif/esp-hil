# Example 1 — Simulation-first: hello world

This example validates the [Level 1: Simulation-first](../../methods/1-simulation-first.md)
method. The same *hello world* program, written in five languages, runs on
three environments — real ESP32-C3 hardware, **esp-emu** (Espressif's official
ESP32-series emulator), and **Wokwi** — and each run verifies that the firmware
boots and prints its console output. No board is required for the simulation
scenarios.

The compiled languages (C, Rust, TinyGo, Arduino) assert the console output of
a built program. The interpreted flavor (MicroPython) asserts it through the
**REPL**: the check drives the interpreter with `print("Hello " + "world!")`
and waits for the output. Both patterns are scriptable, which is what makes
simulation-first testing work.

## Validation matrix

Every cell was run and passed. The console output differs per toolchain, which
is exactly the point of this example — see [Console traps](#console-traps).

| Language | Real ESP32-C3 | esp-emu | Wokwi |
|----------|:-------------:|:-------:|:-----:|
| C (ESP-IDF) | ✅ | ✅ | ✅ |
| Rust (esp-hal, no_std) | ✅ | ✅ | ✅ |
| TinyGo | ✅ | ✅ | ✅ |
| Arduino (ESP32 core) | ✅ | ✅ | ✅ |
| MicroPython | ✅ | ✅ | ✅ |

## What this validates

- A hello-world firmware builds and boots in a simulator, unchanged.
- Console output can be asserted automatically (`--exit-on` for esp-emu,
  `--expect-text` for Wokwi), which is what makes simulation-first testing
  scriptable.
- The same method works across toolchains. Each language has its own console
  quirks. The fixes are small, but you will hit them the moment you move
  firmware between a board, an emulator, and a simulator.

## Layout

Each language is a stand-alone project with the same shape: the source sits
at the top of the language directory, `run-esp-emu.sh` builds and asserts on
esp-emu, and `run-wokwi.sh` builds and asserts on Wokwi. The Wokwi project
files (`wokwi.toml`, `diagram.json`) live next to the source, as they do in
typical Wokwi projects.

```
1-simulation-hello-world/
├── c/              # ESP-IDF hello_world
│   ├── main/, CMakeLists.txt, sdkconfig.defaults   # the project
│   ├── wokwi.toml, diagram.json
│   ├── run-esp-emu.sh
│   └── run-wokwi.sh
├── rust/           # esp-hal, no_std (generated with esp-generate)
│   ├── src/, Cargo.toml, build.rs, .cargo/         # the Cargo project
│   ├── wokwi.toml, diagram.json
│   ├── run-esp-emu.sh
│   └── run-wokwi.sh
├── tinygo/         # TinyGo
│   ├── main.go
│   ├── wokwi.toml, diagram.json
│   ├── run-esp-emu.sh
│   └── run-wokwi.sh
├── arduino/        # Arduino ESP32 core
│   ├── hello/hello.ino                             # the sketch
│   ├── wokwi.toml, diagram.json
│   ├── run-esp-emu.sh
│   └── run-wokwi.sh
└── micropython/    # MicroPython (interpreted; REPL-driven check)
    ├── repl_check.py, scenario.yaml                # REPL check helpers
    ├── wokwi.toml, diagram.json
    ├── run-esp-emu.sh
    └── run-wokwi.sh                                # downloads the firmware
```

Build output goes to `build/` (or `target/` for Rust), which is gitignored.
All scenarios target the **ESP32-C3**.

## Prerequisites

You only need the tools for the languages you want to run.

- **C**: [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/get-started/)
  v5.x or newer, with the ESP32-C3 toolchain (`idf.py` on your PATH).
- **Rust**: a Rust toolchain with the `riscv32imc-unknown-none-elf` target
  (the project's `rust-toolchain.toml` pulls it in) and
  [espflash](https://github.com/esp-rs/espflash):

  ```sh
  cargo install espflash --locked
  ```

- **TinyGo**: [TinyGo](https://tinygo.org/getting-started/install/) 0.41 or
  newer.
- **Arduino**: [arduino-cli](https://docs.arduino.cc/arduino-cli/installation/)
  with the ESP32 core:

  ```sh
  arduino-cli core install esp32:esp32
  ```

- **MicroPython**: no toolchain. The run scripts download the pinned
  prebuilt firmware image for ESP32-C3 from micropython.org, and the esp-emu
  scenario needs `python3` for the REPL check.

- For the esp-emu scenarios: [esp-emu](https://github.com/espressif/esp-emulator)

  ```sh
  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh
  ```

- For the Wokwi scenarios: the [Wokwi CLI](https://docs.wokwi.com/wokwi-ci/cli-installation)
  and a CI token from <https://wokwi.com/dashboard/ci>:

  ```sh
  curl -L https://wokwi.com/ci/install.sh | sh
  export WOKWI_CLI_TOKEN=wok_...
  ```

## Run it

Pick a language and run its scenario. For example, for TinyGo on esp-emu:

```sh
cd tinygo
./run-esp-emu.sh
```

Expected: the firmware boots, prints `Hello world!`, and the emulator exits
with code 0. The Wokwi scenario is the same shape:

```sh
cd tinygo
./run-wokwi.sh
```

Expected: the simulation prints `Hello world!` and the CLI exits with code 0
(it times out with code 42 if the text never appears). The serial output is
saved to `<language>/serial.log`.

To validate on real hardware, flash the firmware with the toolchain's usual
command (`idf.py flash`, `espflash flash`, `tinygo flash`, or
`arduino-cli upload`) and watch the serial monitor. The hardware notes below
tell you which console to look at.

## Console traps

This is the trap family documented in
[howtos/uart-handling-traps.md](../../howtos/uart-handling-traps.md). Every
toolchain here picks a different default console, and each simulator sees a
different subset of them.

- **Two consoles on the ESP32-C3.** UART0 and the USB-Serial-JTAG peripheral
  are separate. On a DevKitM-1, the USB connector is wired to USB-Serial-JTAG,
  not to UART0.
- **Wokwi's serial monitor captures UART0 by default.** It does not show
  USB-Serial-JTAG output unless you tell it to. Chips with a
  USB-Serial-JTAG peripheral (ESP32-C3 among them) can be switched with the
  `serialInterface: "USB_SERIAL_JTAG"` attribute on the board part, and the
  `$serialMonitor` connections then removed from `diagram.json`.
- **esp-emu defaults to "auto" console detection.** Firmware that drives
  USB-Serial-JTAG outside the ESP-IDF console layer (esp-hal, TinyGo, Arduino
  HWCDC) never writes the selector, so "auto" shows nothing. Pass
  `--console usb-jtag` (or `--console uart0`).

How each language deals with it:

| Language | Console used | Fix in this example |
|----------|--------------|---------------------|
| C (ESP-IDF) | UART0 primary, USB-Serial-JTAG secondary | Nothing. ESP-IDF's default config prints to both, so the output is visible everywhere. |
| Rust (esp-hal) | USB-Serial-JTAG (esp-println "auto") | esp-emu runs with `--console usb-jtag`. Wokwi works because esp-println picks UART0 there. |
| TinyGo | USB-Serial-JTAG by default | Default build, same as real hardware. esp-emu runs with `--console usb-jtag`; `diagram.json` sets `serialInterface: "USB_SERIAL_JTAG"` for Wokwi. |
| Arduino | `Serial` maps to HWCDC (USB-Serial-JTAG) when "USB CDC On Boot" is enabled | The sketch prints to `Serial` only. `diagram.json` sets `serialInterface: "USB_SERIAL_JTAG"` so Wokwi captures the same console. |
| MicroPython | UART0 (REPL console) | No compiled script. The check drives the REPL: esp-emu bridges UART0 to TCP (`--uart-tcp` + `repl_check.py`), Wokwi uses an automation scenario (`wait-serial` + `write-serial`), real hardware uses a serial session. |

Two more traps worth knowing:

- **Rust logging is baked in at build time.** `esp_println::logger::init_logger_from_env()`
  reads the `ESP_LOG` environment variable when you build, not when you run.
  Build with `ESP_LOG=info` (or set it in `.cargo/esp-config.toml`, as this
  example does) to see `info!` lines. `esp_println::println!` always writes to
  the console.
- **TinyGo images have no ESP-IDF app descriptor.** Wokwi's bootloader rejects
  them ("Factory app partition is not bootable"). The `diagram.json` in this
  example sets `firmwareOffset: "0"`, which makes the chip's ROM boot the
  image directly — exactly how TinyGo images boot on real hardware.

CircuitPython is a planned addition. On the ESP32-C3 its REPL console sits on
UART0, which CircuitPython's documentation says needs a USB-to-UART converter.
On boards whose USB connector is wired to USB-Serial-JTAG, like the DevKitM-1,
the REPL is therefore not visible over USB. We will add it once a validation
path is settled.

## CI

Each language has its own workflow, triggered when that language's directory
changes, and each can be dispatched manually:

- [example-1-simulation-c.yml](../../.github/workflows/example-1-simulation-c.yml)
- [example-1-simulation-rust.yml](../../.github/workflows/example-1-simulation-rust.yml)
- [example-1-simulation-tinygo.yml](../../.github/workflows/example-1-simulation-tinygo.yml)
- [example-1-simulation-arduino.yml](../../.github/workflows/example-1-simulation-arduino.yml)
- [example-1-simulation-micropython.yml](../../.github/workflows/example-1-simulation-micropython.yml)

The Wokwi jobs run only when the `WOKWI_CLI_TOKEN` repository secret is set.