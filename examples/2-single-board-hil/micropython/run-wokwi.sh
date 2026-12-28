#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 2 (single-board HIL) method on Wokwi with MicroPython.
#
# The Wi-Fi scan check runs through the REPL via a Wokwi automation
# scenario (wait for the prompt, send scan commands, assert the output).
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v wokwi-cli >/dev/null 2>&1; then
    echo "wokwi-cli not found. Install it with:" >&2
    echo "  curl -fsSL https://github.com/wokwi/wokwi-cli/releases/latest/download/wokwi-cli-linuxstatic-\$(uname -m | sed 'x86_64/x64;x86_64/x64;aarch64/arm64;aarch64/arm64')" >&2
    exit 1
fi

if [ -z "${WOKWI_CLI_TOKEN:-}" ]; then
    echo "WOKWI_CLI_TOKEN is not set. Create a token at https://wokwi.com/dashboard/ci" >&2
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

# Wokwi's virtual WiFi provides the open "Wokwi-GUEST" access point.
# The scenario sends the scan commands and asserts that the scan completes.
wokwi-cli . --scenario scenario.yaml \
    --timeout 30000 --serial-log-file serial.log

# Assert that the scan found the virtual access point.
if ! grep -q "AP: Wokwi-GUEST" serial.log; then
    echo "FAIL: 'Wokwi-GUEST' not found in scan output" >&2
    exit 1
fi

echo "Wokwi validation passed: REPL completed Wi-Fi scan and found 'Wokwi-GUEST'."