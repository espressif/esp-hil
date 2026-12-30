#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
"""Deliver main.py to the MicroPython REPL over a TCP UART bridge and assert
the Level 3 markers.

The display script is long and multi-line, so it goes through the REPL in
paste mode (Ctrl-E to enter, Ctrl-D to execute): the REPL buffers the whole
script and runs it as one unit, which avoids the continuation-prompt pitfalls
of sending indented blocks line by line.

main.py prints its markers via runtime concatenation ('MOTION_' + 'DRAWN'),
so the paste-mode echo of the source can never contain the marker strings
themselves. A match on BACKLIGHT_ON / MOTION_DRAWN therefore always comes
from real firmware output.
"""
import os
import socket
import sys
import time

HOST, PORT = "127.0.0.1", int(sys.argv[1]) if len(sys.argv) > 1 else 5555
TIMEOUT = 40.0

# main.py sits beside this script, so locate it relative to the file rather
# than the CWD (the runner invokes this from the track root).
MAIN_PY = os.path.join(os.path.dirname(os.path.abspath(__file__)), "main.py")
with open(MAIN_PY, "rb") as f:
    SCRIPT = f.read()

s = socket.create_connection((HOST, PORT), timeout=5)
s.settimeout(0.5)
buf = b""
deadline = time.time() + TIMEOUT
phase = "probe"  # probe -> paste -> execute
last_probe = 0.0

while time.time() < deadline:
    try:
        chunk = s.recv(4096)
        if chunk:
            buf += chunk
    except socket.timeout:
        pass

    if phase == "probe":
        # The boot banner may scroll past before we connect; probe the REPL
        # with newlines until the prompt comes back.
        if b">>>" in buf:
            s.sendall(b"\x05")  # Ctrl-E: enter paste mode
            phase = "paste"
        elif time.time() - last_probe > 1.0:
            s.sendall(b"\n")
            last_probe = time.time()
    elif phase == "paste":
        # Give the REPL a moment to switch modes, then send the script and
        # finish the paste.
        time.sleep(0.3)
        s.sendall(SCRIPT)
        time.sleep(0.3)
        s.sendall(b"\x04")  # Ctrl-D: execute
        phase = "execute"
    elif phase == "execute":
        if b"MOTION_DRAWN" in buf:
            with open("build/repl_output.txt", "wb") as f:
                f.write(buf)
            if b"BACKLIGHT_ON" not in buf:
                print("FAIL: MOTION_DRAWN seen but BACKLIGHT_ON missing")
                sys.exit(1)
            print("PASS: REPL ran main.py and printed BACKLIGHT_ON + MOTION_DRAWN")
            sys.exit(0)

print("FAIL: 'MOTION_DRAWN' not seen within the timeout")
with open("build/repl_output.txt", "wb") as f:
    f.write(buf)
sys.exit(1)