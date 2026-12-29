#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
# Validate the Rust track of the Level 3 quick HIL rig on esp-emu.
#
# Usage: ./run-esp-emu.sh c3|vocat
#
# The Rust firmware is an ELF, and esp-emu boots ESP-format images, so each
# board's ELF is converted with `espflash save-image --merge` first. The
# firmware brings the panel up over SPI/QSPI, prints BACKLIGHT_ON, then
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

if ! command -v cargo >/dev/null 2>&1; then
    echo "cargo not found. Install Rust from https://rustup.rs/" >&2
    exit 1
fi

if ! command -v espflash >/dev/null 2>&1; then
    echo "espflash not found. Install it from https://esp-rs.github.io/book/" >&2
    exit 1
fi

if ! command -v esp-emu >/dev/null 2>&1; then
    echo "esp-emu not found. Install it with:" >&2
    echo "  curl -fsSL https://raw.githubusercontent.com/espressif/esp-emulator/main/install.sh | sh" >&2
    exit 1
fi

case "$BOARD" in
  c3)
    CHIP="esp32c3"
    DIR="esp32-c3-lcdkit"
    TARGET="riscv32imc-unknown-none-elf"
    BIN="hil-rig-c3-lcdkit"
    ;;
  vocat)
    CHIP="esp32s3"
    DIR="esp32-s3-vocat"
    TARGET="xtensa-esp32s3-none-elf"
    BIN="hil-rig-s3-vocat"
    ;;
esac

# Build the firmware. Each board directory is a standalone Cargo project
# (like the C and TinyGo board projects), so build from inside it.
mkdir -p build
( cd "$DIR" && cargo build --release )

# Convert the ELF to a merged ESP image that esp-emu can boot.
( cd "$DIR" && espflash save-image --chip "$CHIP" --merge \
    "target/$TARGET/release/$BIN" "../build/hil-rig-$BOARD-merged.bin" )

# Both projects print to USB-Serial-JTAG, so capture that console with
# --console usb-jtag.
esp-emu --chip "$CHIP" --firmware "build/hil-rig-$BOARD-merged.bin" \
    --console usb-jtag --exit-on "MOTION_DRAWN" --timeout 30s \
    | tee "build/espemu-$BOARD.log"

# Assert both markers appeared in the captured output.
grep -q "BACKLIGHT_ON" "build/espemu-$BOARD.log"
grep -q "MOTION_DRAWN" "build/espemu-$BOARD.log"

echo "esp-emu validation passed: the firmware printed BACKLIGHT_ON and MOTION_DRAWN."