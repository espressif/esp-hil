#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 2 (single-board HIL) method on esp-emu with the
# TinyGo Wi-Fi scan firmware. esp-emu broadcasts its own soft AP; the
# firmware must find it in its scan and report the result.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v tinygo >/dev/null 2>&1; then
    echo "tinygo not found. Install it from https://tinygo.org/getting-started/install/" >&2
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

# Build the firmware.
mkdir -p build
tinygo build -target esp32c3-generic -o build/wifi-scan.bin .

# esp-emu's built-in soft AP broadcasts the SSID given by --wifi-ssid.
# The firmware's scan must report it. Exit when the scan completes, then
# assert the SSID is in the captured output.
#
# TinyGo prints to USB-Serial-JTAG by default, so capture that console
# with --console usb-jtag.
esp-emu --chip esp32c3 --firmware build/wifi-scan.bin \
    --wifi-ssid esp-hil-ap \
    --console usb-jtag --exit-on "SCAN_DONE" --timeout 30s | tee build/espemu.log

grep -q "AP: esp-hil-ap" build/espemu.log

echo "esp-emu validation passed: the scan found 'esp-hil-ap' and completed."