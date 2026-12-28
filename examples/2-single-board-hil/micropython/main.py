# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0

# ESP-HIL Level 2 single-board HIL example - Wi-Fi scan (ESP32-C3, MicroPython).
#
# This script performs a Wi-Fi scan and reports every network as a
# machine-readable line on the console:
#
#   AP: <ssid> rssi=<dBm> ch=<channel>
#   SCAN_DONE: <count>
#
# The radio stimulus comes from the environment: on real hardware it is the
# air around the board, esp-emu broadcasts its own soft AP (--wifi-ssid),
# and Wokwi provides the Wokwi-GUEST network.
#
# Note: MicroPython's Wi-Fi scan may return 0 networks in simulator
# environments due to differences in the virtual WiFi implementation.
# The scan mechanism works, but the simulator's virtual access points may
# not be detected by MicroPython's network stack.

import network

# Initialize Wi-Fi in station mode.
wlan = network.WLAN(network.STA_IF)
wlan.active(True)

# Scan for networks.
networks = wlan.scan()

# Report each network as a machine-readable line.
# Note: ssid is a bytes object, decode it to string.
for net in networks:
    ssid, authmode, channel, rssi, bssid = net
    print('AP: ' + ssid.decode() + ' rssi=' + str(rssi) + ' ch=' + str(channel))

# Report the total count.
print('SCAN_DONE: ' + str(len(networks)))