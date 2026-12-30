#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
"""Host-side check for the Level 3 quick HIL rig on real hardware.

Resets every board in the rig (or just the one you name) and asserts that
each board's firmware turns the display backlight on and stays alive. The
common marker is BACKLIGHT_ON; liveness is MOTION_DRAWN (the raylib demo's
first frame) or the "board still running" heartbeat, so the same check works
for both firmware styles in the rig.

With --port the check runs against a single board and exits non-zero on
failure; without it, every connected board is checked and the run fails if
any board fails.
"""
import argparse
import glob
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("pyserial is required: pip install pyserial")

BACKLIGHT_ON = "BACKLIGHT_ON"
MOTION_DRAWN = "MOTION_DRAWN"
HEARTBEAT = "board still running"


def find_ports():
    # set() dedupes: on macOS /dev/cu.usb* also matches /dev/cu.usbmodem*,
    # which would otherwise check the same board twice.
    ports = sorted(
        set(
            glob.glob("/dev/cu.usbmodem*")
            + glob.glob("/dev/cu.usb*")
            + glob.glob("/dev/ttyUSB*")
            + glob.glob("/dev/ttyACM*")
        )
    )
    if not ports:
        sys.exit("No serial port found. Connect the boards or pass --port.")
    return ports


def check_port(port, timeout):
    """Reset one board and return (backlight_on, alive)."""
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = 115200
    ser.timeout = 1
    ser.dtr = False
    ser.rts = False
    ser.open()

    # Pulse the reset line (EN via RTS) so the firmware boots fresh.
    ser.setDTR(False)
    ser.setRTS(True)
    time.sleep(0.2)
    ser.setRTS(False)
    time.sleep(0.2)

    buf = b""
    deadline = time.time() + timeout
    while time.time() < deadline:
        chunk = ser.read(4096)
        if chunk:
            buf += chunk
        # MOTION_DRAWN prints once and the heartbeat repeats every 5 s, so
        # either marker is enough to show the firmware is alive.
        if BACKLIGHT_ON.encode() in buf and (
            MOTION_DRAWN.encode() in buf or HEARTBEAT.encode() in buf
        ):
            break

    ser.close()

    # The console emits CRLF line endings; normalize before matching.
    text = buf.decode(errors="replace").replace("\r\n", "\n")
    alive = MOTION_DRAWN in text or HEARTBEAT in text
    return BACKLIGHT_ON in text, alive


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", action="append", default=None,
                        help="serial port to check (repeatable; all boards by default)")
    parser.add_argument("--timeout", type=float, default=30.0,
                        help="seconds to wait per board")
    args = parser.parse_args()

    ports = args.port or find_ports()
    failures = []

    for port in ports:
        print(f"\n=== {port} ===")
        backlight_on, alive = check_port(port, args.timeout)
        print(f"backlight on: {backlight_on}")
        print(f"alive:        {alive}")
        if not backlight_on:
            failures.append(f"{port}: no {BACKLIGHT_ON} marker within {args.timeout:.0f}s")
        elif not alive:
            failures.append(f"{port}: firmware drew no frame and sent no heartbeat")
        else:
            print(f"PASS: {port} turned the backlight on and is still running.")

    if failures:
        sys.exit("FAIL:\n  " + "\n  ".join(failures))

    print(f"\nPASS: {len(ports)} board(s) in the rig turned the backlight on.")


if __name__ == "__main__":
    main()