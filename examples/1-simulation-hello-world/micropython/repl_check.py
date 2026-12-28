#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
"""REPL-driven hello-world check over a TCP UART bridge (esp-emu --uart-tcp).

The boot banner may scroll past before the client connects, so we probe the
REPL with a newline until the prompt comes back, then send
print("Hello world!") and assert the output.
"""
import socket
import sys
import time

HOST, PORT = "127.0.0.1", int(sys.argv[1]) if len(sys.argv) > 1 else 5555
# Concatenation keeps the echoed input from containing "Hello world",
# so the assertion only matches the program's actual output.
CMD = b'print("Hello " + "world!")\n'
EXPECT = b"Hello world"
TIMEOUT = 25.0

s = socket.create_connection((HOST, PORT), timeout=5)
s.settimeout(0.5)
buf = b""
deadline = time.time() + TIMEOUT
sent_cmd = False
last_probe = 0.0
while time.time() < deadline:
    try:
        chunk = s.recv(4096)
        if chunk:
            buf += chunk
    except socket.timeout:
        pass
    if not sent_cmd:
        if b">>>" in buf:
            s.sendall(CMD)
            sent_cmd = True
        elif time.time() - last_probe > 1.0:
            s.sendall(b"\n")
            last_probe = time.time()
    elif EXPECT in buf:
        print("PASS: REPL printed 'Hello world'")
        sys.exit(0)
print("FAIL: 'Hello world' not seen")
sys.exit(1)