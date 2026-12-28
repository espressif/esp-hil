#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 1 (simulation-first) method on esp-emu with Arduino.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

if ! command -v arduino-cli >/dev/null 2>&1; then
    echo "arduino-cli not found. Install it from https://docs.arduino.cc/arduino-cli/installation/" >&2
    exit 1
fi

if ! command -v espflash >/dev/null 2>&1; then
    echo "espflash not found. Install it with:" >&2
    echo "  cargo install espflash --locked" >&2
    exit 1
fi

# "CDCOnBoot=cdc" makes the Arduino Serial object the USB-Serial-JTAG
# peripheral (HWCDC), the same console the sketch prints to.
mkdir -p build
arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc" \
    --output-dir build hello

# Merge bootloader + partition table + app into a single flash image.
espflash save-image --chip esp32c3 --merge \
    build/hello.ino.elf build/hello.merged.bin

# Console trap: the sketch's Serial is HWCDC (USB-Serial-JTAG), so force
# that console in esp-emu; the default "auto" mode shows nothing.
esp-emu --chip esp32c3 --firmware build/hello.merged.bin \
    --console usb-jtag --exit-on "Hello world" --timeout 30s

echo "esp-emu validation passed: firmware printed 'Hello world'."