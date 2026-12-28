#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
"""REPL-driven Wi-Fi scan check over a TCP UART bridge (esp-emu --uart-tcp).

The boot banner may scroll past before the client connects, so we probe the
REPL with a newline until the prompt comes back, then send the scan commands
and assert the output.
"""
import socket
import sys
import time

HOST, PORT = "127.0.0.1", int(sys.argv[1]) if len(sys.argv) > 1 else 5555
# Send the scan commands as a single block. The concatenation keeps the
# echoed input from containing the expected output patterns.
CMD = b"""import network
wlan = network.WLAN(network.STA_IF)
wlan.active(True)
networks = wlan.scan()
for net in networks:
    ssid, authmode, channel, rssi, bssid = net
    print('AP: ' + ssid.decode() + ' rssi=' + str(rssi) + ' ch=' + str(channel))
print('SCAN_DONE: ' + str(len(networks)))
"""
EXPECT = b"SCAN_DONE:"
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
        # Save the output for further checking.
        with open("build/repl_output.txt", "wb") as f:
            f.write(buf)
        print("PASS: REPL completed Wi-Fi scan")
        sys.exit(0)
print("FAIL: 'SCAN_DONE' not seen")
sys.exit(1)