#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 1 (simulation-first) method on esp-emu:
# build the hello_world firmware, run the merged image in the emulator,
# and verify that the console prints "Hello world".
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

idf.py set-target esp32c3
idf.py build
idf.py merge-bin

# Run the merged image. --exit-on stops the emulator with exit code 0
# once the console prints the expected text; --timeout bounds the run.
esp-emu --chip esp32c3 --firmware build/merged-binary.bin --exit-on "Hello world" --timeout 30s

echo "esp-emu validation passed: firmware printed 'Hello world'."