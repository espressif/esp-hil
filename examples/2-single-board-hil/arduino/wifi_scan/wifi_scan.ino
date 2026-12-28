// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 2 single-board HIL example - Wi-Fi scan (ESP32-C3, Arduino).
//
// The firmware scans for access points once at boot and reports every
// network as a machine-readable line on the console:
//
//   AP: <ssid> rssi=<dBm> ch=<channel>
//   SCAN_DONE: <count>
//
// The host-side checks assert that the expected SSID shows up. The radio
// stimulus comes from the environment: on real hardware it is the air
// around the board, esp-emu broadcasts its own soft AP (--wifi-ssid),
// and Wokwi provides the Wokwi-GUEST network.
//
// Console: with "USB CDC On Boot" enabled, Serial maps to the
// USB-Serial-JTAG peripheral (HWCDC). That is what the DevKitM-1's USB
// connector exposes, and what esp-emu captures with --console usb-jtag.
// Wokwi is told to capture the same console via the
// serialInterface = "USB_SERIAL_JTAG" attribute in diagram.json.

#include <WiFi.h>

// Cap the number of networks printed so a dense environment cannot
// exhaust the heap or flood the console.
#define MAX_PRINTED_APS 32

void setup() {
  Serial.begin(115200);
  // Give the console time to settle before the first print.
  delay(1000);

  // Set station mode. The Arduino WiFi library handles the underlying
  // ESP-IDF Wi-Fi initialization automatically.
  WiFi.mode(WIFI_STA);

  // Scan for networks. The scan is blocking and returns the number of
  // networks found.
  int n = WiFi.scanNetworks();

  // Report each network as a machine-readable line.
  int to_print = n > MAX_PRINTED_APS ? MAX_PRINTED_APS : n;
  for (int i = 0; i < to_print; i++) {
    Serial.printf("AP: %s rssi=%d ch=%d\n",
                  WiFi.SSID(i).c_str(),
                  WiFi.RSSI(i),
                  WiFi.channel(i));
  }

  // Report the total count (even if we printed fewer).
  Serial.printf("SCAN_DONE: %d\n", n);
}

void loop() {
  // Keep the firmware alive so the host can observe the console.
  delay(1000);
}