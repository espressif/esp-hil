#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 2 (single-board HIL) method on Wokwi with the
# TinyGo Wi-Fi scan firmware. Wokwi provides the Wokwi-GUEST virtual
# access point; the firmware's scan must find it.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v tinygo >/dev/null 2>&1; then
    echo "tinygo not found. Install it from https://tinygo.org/getting-started/install/" >&2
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

# Build the firmware.
mkdir -p build
tinygo build -target esp32c3-generic -o build/wifi-scan.bin .

# TinyGo produces a single binary image. Wokwi needs firmwareOffset: "0"
# because TinyGo images have no ESP-IDF app descriptor.
wokwi-cli . --expect-text "Wokwi-GUEST" --timeout 30000 --serial-log-file serial.log

echo "Wokwi validation passed: the scan found 'Wokwi-GUEST'."