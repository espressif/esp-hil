#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 3 (quick HIL rig) method on esp-emu with the
# ESP32-C3-LCDkit board project.
#
# esp-emu does not model the LCD panel. The firmware brings the panel up over
# SPI and then prints the BACKLIGHT_ON marker before the raylib render loop
# starts, so esp-emu can boot the firmware and the assertion still holds. The
# render loop itself is not emulated; visual output needs real hardware.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

# A stale generated sdkconfig would shadow sdkconfig.defaults, so always
# build from the board's own defaults.
rm -f sdkconfig
idf.py build
idf.py merge-bin

# Exit as soon as the backlight marker appears; --timeout bounds the run.
esp-emu --chip esp32c3 --firmware build/merged-binary.bin \
    --exit-on "BACKLIGHT_ON" --timeout 30s | tee build/espemu.log

grep -q "BACKLIGHT_ON" build/espemu.log

echo "esp-emu validation passed: the backlight came on."