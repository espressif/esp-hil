#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 1 (simulation-first) method on Wokwi with TinyGo.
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

if ! command -v tinygo >/dev/null 2>&1; then
    echo "tinygo not found. Install it from https://tinygo.org/getting-started/install/" >&2
    exit 1
fi

mkdir -p build

# Default build: TinyGo prints to USB-Serial-JTAG, the same console as
# real hardware. diagram.json points Wokwi's serial monitor at that
# console with serialInterface = "USB_SERIAL_JTAG".
tinygo build -target esp32c3-generic -o build/hello.bin main.go

# diagram.json also sets firmwareOffset = "0" so the ROM boots the TinyGo
# image directly (TinyGo images have no ESP-IDF app descriptor, so
# Wokwi's bootloader would reject them otherwise).
wokwi-cli . --expect-text "Hello world" --timeout 30000 --serial-log-file serial.log

echo "Wokwi validation passed: firmware printed 'Hello world'."