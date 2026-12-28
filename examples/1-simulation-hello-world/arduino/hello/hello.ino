// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 1 simulation example - Arduino (ESP32-C3).
//
// Console: with "USB CDC On Boot" enabled, Serial maps to the
// USB-Serial-JTAG peripheral (HWCDC). That is what the DevKitM-1's USB
// connector exposes, and what esp-emu captures with --console usb-jtag.
// Wokwi is told to capture the same console via the
// serialInterface = "USB_SERIAL_JTAG" attribute in diagram.json.

void setup() {
  Serial.begin(115200);
  // Give the console time to settle before the first print.
  delay(1000);
  Serial.println("Hello world!");
  Serial.println("This is an Arduino ESP32-C3 simulation check");
}

void loop() {
  delay(1000);
}