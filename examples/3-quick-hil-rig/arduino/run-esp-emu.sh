#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Arduino track of the Level 3 quick HIL rig on esp-emu.
#
# Usage: ./run-esp-emu.sh c3|vocat
#
# esp-emu does not model the LCD panel. The firmware brings the panel up over
# SPI/QSPI and prints BACKLIGHT_ON, then renders the first frame and prints
# MOTION_DRAWN. esp-emu boots the firmware and asserts both markers. Visual
# output (colors, orientation, byte order) needs real hardware.
set -euo pipefail

cd "$(dirname "$0")"

BOARD="${1:-}"
if [[ "$BOARD" != "c3" && "$BOARD" != "vocat" ]]; then
    echo "Usage: $0 c3|vocat" >&2
    exit 1
fi

if ! command -v arduino-cli >/dev/null 2>&1; then
    echo "arduino-cli not found. Install it from https://docs.arduino.cc/arduino-cli/installation/" >&2
    exit 1
fi

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

case "$BOARD" in
  c3)
    SKETCH_DIR="esp32-c3-lcdkit"
    FQBN="esp32:esp32:esp32c3:CDCOnBoot=cdc"
    CHIP="esp32c3"
    ;;
  vocat)
    SKETCH_DIR="esp32-s3-vocat"
    FQBN="esp32:esp32:esp32s3:PSRAM=opi,CDCOnBoot=cdc"
    CHIP="esp32s3"
    ;;
esac

echo "=== Building $SKETCH_DIR ($CHIP) ==="
arduino-cli compile --fqbn "$FQBN" --output-dir "$SKETCH_DIR/build" "$SKETCH_DIR"

MERGED="$SKETCH_DIR/build/$SKETCH_DIR.ino.merged.bin"
if [[ ! -f "$MERGED" ]]; then
    echo "ERROR: merged.bin not found at $MERGED" >&2
    exit 1
fi

echo "=== Running esp-emu ($CHIP) ==="
esp-emu --chip "$CHIP" --firmware "$MERGED" \
    --console usb-jtag --exit-on "MOTION_DRAWN" --timeout 30s \
    | tee "$SKETCH_DIR/build/espemu.log"

# Assert both markers appeared in the captured output.
grep -q "BACKLIGHT_ON" "$SKETCH_DIR/build/espemu.log"
grep -q "MOTION_DRAWN" "$SKETCH_DIR/build/espemu.log"

echo "esp-emu validation passed: $BOARD printed BACKLIGHT_ON and MOTION_DRAWN."