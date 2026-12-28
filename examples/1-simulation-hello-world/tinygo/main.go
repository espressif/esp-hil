// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 1 simulation example - TinyGo (ESP32-C3).
//
// Console: TinyGo prints to USB-Serial-JTAG by default, which is what the
// DevKitM-1's USB connector exposes. The simulation environments are told
// to capture that console: esp-emu with --console usb-jtag, and Wokwi via
// the serialInterface = "USB_SERIAL_JTAG" attribute in diagram.json.
package main

import "time"

func main() {
	println("Hello world!")
	println("This is a TinyGo ESP32-C3 simulation check")
	for {
		time.Sleep(time.Second)
	}
}
