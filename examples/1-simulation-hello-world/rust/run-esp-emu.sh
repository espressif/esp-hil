#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 1 (simulation-first) method on esp-emu with the
# Rust (esp-hal, no_std) firmware.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

if ! command -v espflash >/dev/null 2>&1; then
    echo "espflash not found. Install it with:" >&2
    echo "  cargo install espflash --locked" >&2
    exit 1
fi

cargo build

# Merge bootloader + partition table + app into a single flash image.
espflash save-image --chip esp32c3 --merge \
    target/riscv32imc-unknown-none-elf/debug/hello-world hello-world.merged.bin

# Console trap: esp-hal drives USB-Serial-JTAG directly and never writes
# the ESP-IDF console selector, so esp-emu's default "auto" mode shows
# nothing. Force the USB-JTAG console with --console usb-jtag.
esp-emu --chip esp32c3 --firmware hello-world.merged.bin \
    --console usb-jtag --exit-on "Hello world" --timeout 30s

echo "esp-emu validation passed: firmware printed 'Hello world'."