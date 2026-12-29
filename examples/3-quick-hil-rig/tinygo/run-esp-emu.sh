#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the TinyGo track of the Level 3 quick HIL rig on esp-emu.
#
# Usage: ./run-esp-emu.sh c3|vocat
#
# The firmware brings the panel up over SPI, prints BACKLIGHT_ON, then
# renders the first frame and prints MOTION_DRAWN. esp-emu boots the firmware
# and exits on the motion marker; the script asserts both markers. esp-emu
# does not model the LCD panel, so visual output (colors, orientation, byte
# order) needs real hardware.
set -euo pipefail

cd "$(dirname "$0")"

BOARD="${1:-}"
if [[ "$BOARD" != "c3" && "$BOARD" != "vocat" ]]; then
    echo "Usage: $0 c3|vocat" >&2
    exit 1
fi

if ! command -v tinygo >/dev/null 2>&1; then
    echo "tinygo not found. Install it from https://tinygo.org/getting-started/install/" >&2
    exit 1
fi

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

case "$BOARD" in
  c3)
    TARGET="esp32c3-generic"
    CHIP="esp32c3"
    DIR="esp32-c3-lcdkit"
    ;;
  vocat)
    TARGET="esp32s3-generic"
    CHIP="esp32s3"
    DIR="esp32-s3-vocat"
    ;;
esac

# Build the firmware. Each board directory is a standalone Go module (like the
# C and Rust board projects), so build from inside it.
mkdir -p build
( cd "$DIR" && tinygo build -target "$TARGET" -o "../build/hil-rig-$BOARD.bin" . )

# TinyGo prints to USB-Serial-JTAG by default, so capture that console
# with --console usb-jtag.
esp-emu --chip "$CHIP" --firmware "build/hil-rig-$BOARD.bin" \
    --console usb-jtag --exit-on "MOTION_DRAWN" --timeout 30s \
    | tee "build/espemu-$BOARD.log"

# Assert both markers appeared in the captured output.
grep -q "BACKLIGHT_ON" "build/espemu-$BOARD.log"
grep -q "MOTION_DRAWN" "build/espemu-$BOARD.log"

echo "esp-emu validation passed: the firmware printed BACKLIGHT_ON and MOTION_DRAWN."