#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
"""Host-side check for the Level 2 Wi-Fi scan example on real hardware.

Connects to the ESP32-C3 over USB-Serial-JTAG, resets the board, and
asserts that the firmware's scan output appears:

  AP: <ssid> rssi=<dBm> ch=<channel>
  SCAN_DONE: <count>

By default the check requires at least one access point (the air around
the board is the radio stimulus). Use --expect-ssid to assert a specific
network instead.
"""
import argparse
import glob
import re
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("pyserial is required: pip install pyserial")

AP_LINE = re.compile(r"^AP: (.*) rssi=(-?\d+) ch=(\d+)$")
SCAN_DONE = re.compile(r"^SCAN_DONE: (\d+)$", re.MULTILINE)


def find_port():
    ports = sorted(
        glob.glob("/dev/cu.usbmodem*")
        + glob.glob("/dev/cu.usb*")
        + glob.glob("/dev/ttyUSB*")
        + glob.glob("/dev/ttyACM*")
    )
    if not ports:
        sys.exit("No serial port found. Connect the board or pass --port.")
    return ports[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default=None, help="serial port (auto-detected by default)")
    parser.add_argument("--expect-ssid", default=None, help="assert this SSID appears in the scan")
    parser.add_argument("--timeout", type=float, default=30.0, help="seconds to wait for the scan")
    args = parser.parse_args()

    port = args.port or find_port()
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

    print(f"Listening on {port} for the scan output (max {args.timeout:.0f}s)...")
    buf = b""
    deadline = time.time() + args.timeout
    scan_done = False
    while time.time() < deadline:
        chunk = ser.read(4096)
        if chunk:
            buf += chunk
            sys.stdout.write(chunk.decode(errors="replace"))
            sys.stdout.flush()
        if b"SCAN_DONE" in buf:
            scan_done = True
            break

    ser.close()

    if not scan_done:
        sys.exit("FAIL: no SCAN_DONE line within the timeout.")

    # The console emits CRLF line endings; normalize before parsing.
    text = buf.decode(errors="replace").replace("\r\n", "\n")
    aps = [m.groups() for line in text.splitlines() if (m := AP_LINE.match(line))]
    done = SCAN_DONE.search(text)
    count = int(done.group(1)) if done else 0

    print(f"\nParsed {len(aps)} AP lines, SCAN_DONE reports {count} access point(s).")

    if args.expect_ssid:
        found = any(ssid == args.expect_ssid for ssid, _, _ in aps)
        if not found:
            sys.exit(f"FAIL: '{args.expect_ssid}' not found in the scan output.")
        print(f"PASS: '{args.expect_ssid}' found in the scan.")
        return

    if count < 1:
        sys.exit(
            "FAIL: the scan found no access points. The board needs at least "
            "one network in range, or pass --expect-ssid for a specific one."
        )
    print(f"PASS: scan completed with {count} access point(s).")


if __name__ == "__main__":
    main()