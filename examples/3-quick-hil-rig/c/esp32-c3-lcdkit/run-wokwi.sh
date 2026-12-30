#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 3 (quick HIL rig) method on Wokwi with the
# ESP32-C3-LCDkit board project.
#
# Wokwi has no model for the LCD panel. The firmware brings the panel up over
# SPI and then prints the BACKLIGHT_ON marker before the raylib render loop
# starts, so Wokwi can boot the firmware and the assertion still holds. The
# render loop itself is not emulated; visual output needs real hardware.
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

# A stale generated sdkconfig would shadow sdkconfig.defaults, so always
# build from the board's own defaults.
rm -f sdkconfig
idf.py build

# --expect-text fails the run if the marker never shows up; --timeout bounds
# the run (exit code 42 on timeout).
wokwi-cli . --expect-text "BACKLIGHT_ON" --timeout 30000 --serial-log-file serial.log

echo "Wokwi validation passed: the backlight came on."