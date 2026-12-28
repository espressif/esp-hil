#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 1 (simulation-first) method on Wokwi with Arduino.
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

if ! command -v arduino-cli >/dev/null 2>&1; then
    echo "arduino-cli not found. Install it from https://docs.arduino.cc/arduino-cli/installation/" >&2
    exit 1
fi

# diagram.json sets serialInterface = "USB_SERIAL_JTAG", so Wokwi's serial
# monitor captures the same USB-Serial-JTAG console the sketch prints to.
mkdir -p build
arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc" \
    --output-dir build hello

# The application-only image is enough: Wokwi supplies its own bootloader
# and a default partition table (see wokwi.toml).
wokwi-cli . --expect-text "Hello world" --timeout 30000 --serial-log-file serial.log

echo "Wokwi validation passed: firmware printed 'Hello world'."