#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 2 (single-board HIL) method on Wokwi with the
# Arduino Wi-Fi scan firmware. Wokwi provides the Wokwi-GUEST virtual
# access point; the firmware's scan must find it.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v arduino-cli >/dev/null 2>&1; then
    echo "arduino-cli not found. Install it from https://docs.arduino.cc/arduino-cli/installation/" >&2
    exit 1
fi

if ! command -v wokwi-cli >/dev/null 2>&1; then
    echo "wokwi-cli not found. Install it with:" >&2
    echo "  curl -fsSL https://github.com/wokwi/wokwi-cli/releases/latest/download/wokwi-cli-linuxstatic-\$(uname -m | sed 'x86_64/x64;x86_64/x64;aarch64/arm64;aarch64/arm64')" >&2
    exit 1
fi

if [ -z "${WOKWI_CLI_TOKEN:-}" ]; then
    echo "WOKWI_CLI_TOKEN is not set. Create a token at https://wokwi.com/dashboard/ci" >&2
    exit 1
fi

# "CDCOnBoot=cdc" makes the Arduino Serial object the USB-Serial-JTAG
# peripheral (HWCDC), the same console the sketch prints to.
mkdir -p build
arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc" \
    --output-dir build wifi_scan

# The application-only image is enough: Wokwi supplies its own bootloader
# and a default partition table (see wokwi.toml).
#
# Wokwi's virtual WiFi provides the open "Wokwi-GUEST" access point.
# --expect-text fails the run if the SSID never shows up in the scan;
# --timeout bounds the run (exit code 42 on timeout).
# diagram.json sets serialInterface = "USB_SERIAL_JTAG" so Wokwi captures
# the same console the firmware prints to.
wokwi-cli . --expect-text "Wokwi-GUEST" --timeout 30000 --serial-log-file serial.log

echo "Wokwi validation passed: the scan found 'Wokwi-GUEST'."