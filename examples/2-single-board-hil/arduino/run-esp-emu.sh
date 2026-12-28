#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 2 (single-board HIL) method on esp-emu with the
# Arduino Wi-Fi scan firmware. esp-emu broadcasts its own soft AP; the
# firmware must find it in its scan and report the result.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v arduino-cli >/dev/null 2>&1; then
    echo "arduino-cli not found. Install it from https://docs.arduino.cc/arduino-cli/installation/" >&2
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

# "CDCOnBoot=cdc" makes the Arduino Serial object the USB-Serial-JTAG
# peripheral (HWCDC), the same console the sketch prints to.
mkdir -p build
arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc" \
    --output-dir build wifi_scan

# Merge bootloader + partition table + app into a single flash image.
espflash save-image --chip esp32c3 --merge \
    build/wifi_scan.ino.elf build/wifi_scan.merged.bin

# esp-emu's built-in soft AP broadcasts the SSID given by --wifi-ssid.
# The firmware's scan must report it. Exit when the scan completes, then
# assert the SSID is in the captured output.
#
# The firmware prints to USB-Serial-JTAG (HWCDC via CDCOnBoot=cdc), so
# capture that console with --console usb-jtag.
esp-emu --chip esp32c3 --firmware build/wifi_scan.merged.bin \
    --wifi-ssid esp-hil-ap \
    --console usb-jtag --exit-on "SCAN_DONE" --timeout 30s | tee build/espemu.log

grep -q "AP: esp-hil-ap" build/espemu.log

echo "esp-emu validation passed: the scan found 'esp-hil-ap' and completed."