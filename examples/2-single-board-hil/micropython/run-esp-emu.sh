#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 2 (single-board HIL) method on esp-emu with MicroPython.
#
# MicroPython is interpreted: the firmware is the prebuilt image from
# micropython.org, and the Wi-Fi scan check runs through the REPL
# (esp-emu bridges UART0 to TCP; repl_check.py drives the prompt).
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

if ! command -v python3 >/dev/null 2>&1; then
    echo "python3 is required for the REPL check." >&2
    exit 1
fi

# Pinned MicroPython release for ESP32-C3 (ESP32_GENERIC_C3 board).
MPY_VERSION="ESP32_GENERIC_C3-20260824-v1.29.0"
FIRMWARE="build/${MPY_VERSION}.bin"
URL="https://micropython.org/resources/firmware/${MPY_VERSION}.bin"

mkdir -p build
if [ ! -f "$FIRMWARE" ]; then
    echo "Downloading MicroPython firmware..."
    curl -fsSL -o "$FIRMWARE" "$URL"
fi

# Start esp-emu with UART0 bridged to TCP and its built-in soft AP,
# then drive the REPL.
esp-emu --chip esp32c3 --firmware "$FIRMWARE" \
    --wifi-ssid esp-hil-ap \
    --uart-tcp 127.0.0.1:5555 --timeout 30s > build/espemu.log 2>&1 &
EMU_PID=$!

# Wait for the TCP bridge to come up (max 10 s).
for _ in $(seq 1 20); do
    if python3 -c "import socket; socket.create_connection(('127.0.0.1', 5555), timeout=1)" 2>/dev/null; then
        break
    fi
    sleep 0.5
done

python3 repl_check.py 5555
RC=$?

kill "$EMU_PID" 2>/dev/null || true
wait "$EMU_PID" 2>/dev/null || true

if [ "$RC" -ne 0 ]; then
    echo "esp-emu REPL check failed. Emulator log:" >&2
    tail -5 build/espemu.log >&2
    exit "$RC"
fi

# Assert that the scan found the emulator's soft AP.
if ! grep -q "AP: esp-hil-ap" build/repl_output.txt; then
    echo "FAIL: 'esp-hil-ap' not found in scan output" >&2
    exit 1
fi

echo "esp-emu validation passed: REPL completed Wi-Fi scan and found 'esp-hil-ap'."