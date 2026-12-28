#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 2 (single-board HIL) method on esp-emu with the
# Wi-Fi scan firmware. esp-emu broadcasts its own soft AP; the firmware
# must find it in its scan and report the result.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v idf.py >/dev/null 2>&1; then
    echo "idf.py not found. Source the ESP-IDF export script first:" >&2
    echo "  . \$IDF_PATH/export.sh" >&2
    exit 1
fi

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

idf.py set-target esp32c3
idf.py build
idf.py merge-bin

# esp-emu's built-in soft AP broadcasts the SSID given by --wifi-ssid.
# The firmware's scan must report it. Exit when the scan completes, then
# assert the SSID is in the captured output.
mkdir -p build
esp-emu --chip esp32c3 --firmware build/merged-binary.bin \
    --wifi-ssid esp-hil-ap \
    --exit-on "SCAN_DONE" --timeout 30s | tee build/espemu.log

grep -q "AP: esp-hil-ap" build/espemu.log

echo "esp-emu validation passed: the scan found 'esp-hil-ap' and completed."