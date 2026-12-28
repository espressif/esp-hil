#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Level 1 (simulation-first) method on Wokwi:
# build the hello_world firmware, run it in the Wokwi CI simulator,
# and verify that the console prints "Hello world".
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

idf.py set-target esp32c3
idf.py build

# Run the simulation. --expect-text fails the run if the text never appears;
# --timeout bounds the run (exit code 42 on timeout, 0 when the expected
# text is seen).
wokwi-cli . --expect-text "Hello world" --timeout 30000 --serial-log-file serial.log

echo "Wokwi validation passed: firmware printed 'Hello world'."