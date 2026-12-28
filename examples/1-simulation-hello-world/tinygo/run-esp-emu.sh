#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 1 (simulation-first) method on esp-emu with TinyGo.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

if ! command -v tinygo >/dev/null 2>&1; then
    echo "tinygo not found. Install it from https://tinygo.org/getting-started/install/" >&2
    exit 1
fi

mkdir -p build

# Default build: TinyGo prints to USB-Serial-JTAG, the same console as
# real hardware. esp-emu must be told to capture it (--console usb-jtag),
# because TinyGo never writes the ESP-IDF console selector.
tinygo build -target esp32c3-generic -o build/hello.bin main.go

esp-emu --chip esp32c3 --firmware build/hello.bin \
    --console usb-jtag --exit-on "Hello world" --timeout 30s

echo "esp-emu validation passed: firmware printed 'Hello world'."