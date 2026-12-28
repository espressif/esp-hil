# Example 2 — Single-board HIL: Wi-Fi scan

This example validates the [Level 2: Single-board HIL](../../methods/2-single-board-hil.md)
method. One ESP32-C3 board on your desk, a host machine that flashes the
firmware over USB and asserts its results over serial.

The firmware scans for Wi-Fi access points once at boot and reports every
network as a machine-readable line:

```
AP: javorovy2 rssi=-79 ch=6
AP: TP-Link_7C84 rssi=-84 ch=11
SCAN_DONE: 28
```

The radio stimulus comes from the environment, and the same firmware logic
runs in all three validation environments:

| Environment | Radio stimulus | Assertion |
|-------------|----------------|-----------|
| Real ESP32-C3 | the access points around the board | `SCAN_DONE` + at least one AP (or `--expect-ssid`) |
| esp-emu | the emulator's built-in soft AP (`--wifi-ssid esp-hil-ap`) | the SSID `esp-hil-ap` appears in the scan |
| Wokwi | the virtual `Wokwi-GUEST` access point | the SSID `Wokwi-GUEST` appears in the scan |

This is the Level 2 loop in its purest form: **radio stimulus → firmware
response → host assertion**.

## Flavors

The example is provided in several toolchains. The firmware logic is the
same in every flavor — a station-mode scan that prints `AP:` / `SCAN_DONE:`
lines — so the host-side check and the assertions do not change. Pick the
flavor that matches your toolchain.

| Flavor | Toolchain | Directory |
|--------|-----------|-----------|
| C | ESP-IDF | [`c/`](c/) |
| Rust | esp-hal (no_std) + esp-radio | [`rust/`](rust/) |
| TinyGo | TinyGo + espradio | [`tinygo/`](tinygo/) |
| Arduino | Arduino WiFi library | [`arduino/`](arduino/) |
| MicroPython | MicroPython + network.WLAN | [`micropython/`](micropython/) |

## Validation matrix

Every cell below was run and passed (ESP32-C3-LCD-Kit board for the hardware
runs; any ESP32-C3 devkit works).

| Flavor | Real ESP32-C3 (`check-hardware.py`) | esp-emu (`run-esp-emu.sh`) | Wokwi (`run-wokwi.sh`) |
|--------|:-----------------------------------:|:--------------------------:|:----------------------:|
| C | ✅ | ✅ | ✅ |
| Rust | ✅ | ✅ | ✅ |
| TinyGo | ✅ | ✅ | ✅ |
| Arduino | ✅ | ✅ | ✅ |
| MicroPython | ✅ | ⚠️ | ⚠️ |

## What this validates

- A host script can drive a real board end to end: reset it over the
  USB-Serial-JTAG lines, capture the console, and assert structured output.
- The same firmware logic passes on real silicon, in the emulator, and in
  the simulator — the radio stimulus differs, the assertion pattern does not.
- Machine-readable console output (`AP:` / `SCAN_DONE:` lines) is what makes
  the check scriptable. Human-oriented log formatting is not enough.

## Layout

```
2-single-board-hil/
├── check-hardware.py   # shared host-side check: reset, capture, assert
├── c/                  # C (ESP-IDF) flavor
│   ├── main/
│   │   └── wifi_scan_main.c
│   ├── CMakeLists.txt
│   ├── sdkconfig.defaults
│   ├── run-esp-emu.sh
│   ├── run-wokwi.sh
│   ├── wokwi.toml
│   └── diagram.json
├── rust/               # Rust (esp-hal, no_std) flavor
│   ├── src/bin/main.rs
│   ├── Cargo.toml
│   ├── build.rs
│   ├── run-esp-emu.sh
│   ├── run-wokwi.sh
│   ├── wokwi.toml
│   └── diagram.json
├── tinygo/             # TinyGo + espradio flavor
│   ├── main.go
│   ├── go.mod
│   ├── run-esp-emu.sh
│   ├── run-wokwi.sh
│   ├── wokwi.toml
│   └── diagram.json
├── arduino/            # Arduino WiFi library flavor
│   ├── wifi_scan/
│   │   └── wifi_scan.ino
│   ├── run-esp-emu.sh
│   ├── run-wokwi.sh
│   ├── wokwi.toml
│   └── diagram.json
└── micropython/        # MicroPython + network.WLAN flavor
    ├── main.py
    ├── repl_check.py
    ├── scenario.yaml
    ├── run-esp-emu.sh
    ├── run-wokwi.sh
    ├── wokwi.toml
    └── diagram.json
```

Each flavor directory is self-contained: it holds the firmware, its build
files, and the two simulation scenarios. The hardware check
(`check-hardware.py`) is shared — it only reads the console, so it works with
any flavor's firmware.

The Wokwi diagrams use a generic ESP32-C3 devkit board — the example does not
touch the LCD-Kit's display, knob, or LED, so any ESP32-C3 board works.

## Prerequisites

Common to every flavor:

- **A USB cable and an ESP32-C3 board** for the hardware check. The board
  enumerates as USB-Serial-JTAG (`/dev/cu.usbmodem*` on macOS,
  `/dev/ttyACM*` on Linux).
- **pyserial** for the hardware check: `pip install pyserial`
- **esp-emu** for the emulator scenario (see the
  [Level 1 example](../1-simulation-hello-world/README.md#prerequisites)).
- **wokwi-cli** + a `WOKWI_CLI_TOKEN` for the Wokwi scenario.

Per flavor:

- **C**: ESP-IDF (v5.2 or newer, validated with v6.2/v6.3) with the ESP32-C3
  target. Source the export script before running anything:
  `. $IDF_PATH/export.sh`
- **Rust**: a Rust toolchain (stable, 1.100 or newer) with the
  `riscv32imc-unknown-none-elf` target, plus `espflash`
  (`cargo install espflash --locked`). The project pins its toolchain in
  `rust-toolchain.toml`.
- **Arduino**: `arduino-cli` with the ESP32 core installed. Install the
  core with `arduino-cli core install esp32:esp32`.
- **TinyGo**: TinyGo 0.45.0 or newer with the `espradio` package. Install
  TinyGo from [tinygo.org](https://tinygo.org/getting-started/install/).
- **MicroPython**: No build step required. The example uses a prebuilt
  MicroPython firmware from micropython.org. The Wi-Fi scan runs through
  the REPL (esp-emu bridges UART0 to TCP; Wokwi uses a scenario file).

## Run it

### Real hardware

Flash the flavor's firmware, then run the shared host-side check from this
directory. The check resets the board over the serial lines, captures the
console, and asserts the scan output:

```sh
# C
cd c && idf.py set-target esp32c3 && idf.py -p <PORT> flash && cd ..
# Rust
cd rust && cargo build && espflash flash --chip esp32c3 \
    target/riscv32imc-unknown-none-elf/debug/wifi-scan && cd ..
# TinyGo
cd tinygo && tinygo flash -target esp32c3-generic . && cd ..
# Arduino
cd arduino && arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc" \
    --output-dir build wifi_scan && arduino-cli upload --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc" \
    --port <PORT> --input-dir build wifi_scan && cd ..
# MicroPython
# Flash MicroPython firmware, then use mpremote or pyserial to run main.py

python3 check-hardware.py --port <PORT>
```

By default the check requires at least one access point in range. To assert a
specific network (yours, for example):

```sh
python3 check-hardware.py --port <PORT> --expect-ssid "MyNetwork"
```

### esp-emu

Each flavor builds its firmware, starts esp-emu with its built-in soft AP
broadcasting `esp-hil-ap`, and asserts the scan reports it:

```sh
cd c    # or: cd rust, or: cd tinygo, or: cd arduino, or: cd micropython
./run-esp-emu.sh
```

### Wokwi

Each flavor builds its firmware and runs the Wokwi CI simulation, asserting
the scan finds the virtual `Wokwi-GUEST` access point:

```sh
cd c    # or: cd rust, or: cd tinygo, or: cd arduino, or: cd micropython
./run-wokwi.sh
```

## Notes

- **Scan time.** A full-channel scan takes a few seconds on real hardware and
  in the simulators. All scenarios are bounded by a 30-second timeout.
- **Hidden networks.** The C scan uses `show_hidden = true`; hidden networks
  appear with an empty SSID.
- **TODO: MicroPython simulator limitation.** MicroPython's Wi-Fi scan completes
  and reports `SCAN_DONE`, but returns 0 networks in esp-emu and Wokwi. The
  scan uses the same ESP-IDF API as the C flavor (`esp_wifi_scan_start`), so
  the issue is likely in MicroPython's network stack initialization or timing
  in the emulator environment. Real hardware works correctly. **MicroPython
  simulation scenarios are not run in CI until this is resolved.**
- **Why not the LCD-Kit peripherals?** The board's display, knob, and RGB LED
  are visual outputs — a host script cannot assert them without a camera. The
  Wi-Fi radio is the one board capability that closes the loop from the host.

## CI

The simulation scenarios run in per-flavor workflows, triggered when that
flavor's directory changes, and dispatchable manually:

- [example-2-single-board-c.yml](../../.github/workflows/example-2-single-board-c.yml)
- [example-2-single-board-rust.yml](../../.github/workflows/example-2-single-board-rust.yml)
- [example-2-single-board-tinygo.yml](../../.github/workflows/example-2-single-board-tinygo.yml)
- [example-2-single-board-arduino.yml](../../.github/workflows/example-2-single-board-arduino.yml)

**Note:** MicroPython simulation scenarios are not run in CI due to a known
limitation where the scan returns 0 networks in simulator environments. See
the Notes section above.

The hardware check needs a connected board, so it runs locally only.

The Wokwi step runs only when the `WOKWI_CLI_TOKEN` repository secret is set.