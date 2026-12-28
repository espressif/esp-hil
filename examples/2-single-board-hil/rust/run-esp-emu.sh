#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 2 (single-board HIL) method on esp-emu with the
# Rust (esp-hal, no_std) Wi-Fi scan firmware. esp-emu broadcasts its own
# soft AP; the firmware must find it in its scan and report the result.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v cargo >/dev/null 2>&1; then
    echo "cargo not found. Install Rust from https://rustup.rs" >&2
    exit 1
fi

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
mkdir -p build
espflash save-image --chip esp32c3 --merge \
    target/riscv32imc-unknown-none-elf/debug/wifi-scan build/wifi-scan.merged.bin

# esp-emu's built-in soft AP broadcasts the SSID given by --wifi-ssid.
# The firmware's scan must report it. Exit when the scan completes, then
# assert the SSID is in the captured output.
#
# The firmware prints to USB-Serial-JTAG (esp-println "jtag-serial"), so
# capture that console with --console usb-jtag.
esp-emu --chip esp32c3 --firmware build/wifi-scan.merged.bin \
    --wifi-ssid esp-hil-ap \
    --console usb-jtag --exit-on "SCAN_DONE" --timeout 30s | tee build/espemu.log

grep -q "AP: esp-hil-ap" build/espemu.log

echo "esp-emu validation passed: the scan found 'esp-hil-ap' and completed."