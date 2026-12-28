#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 1 (simulation-first) method on Wokwi with MicroPython.
#
# The hello-world check runs through the REPL via a Wokwi automation
# scenario (wait for the prompt, send print, assert the output).
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v wokwi-cli >/dev/null 2>&1; then
    echo "wokwi-cli not found. Install it with:" >&2
    echo "  curl -L https://wokwi.com/ci/install.sh | sh" >&2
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

wokwi-cli . --scenario scenario.yaml \
    --timeout 30000 --serial-log-file serial.log

echo "Wokwi validation passed: REPL printed 'Hello world'."