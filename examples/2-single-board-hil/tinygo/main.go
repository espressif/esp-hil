// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 2 single-board HIL example - Wi-Fi scan (ESP32-C3, TinyGo).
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

package main

import (
	"time"

	"tinygo.org/x/espradio"
)

// Cap the number of networks printed so a dense environment cannot
// exhaust the heap or flood the console.
const maxPrintedAPs = 32

func main() {
	// Give the console time to settle before the first print.
	time.Sleep(time.Second)

	// Initialize and start the Wi-Fi radio.
	if err := espradio.Enable(espradio.Config{}); err != nil {
		println("SCAN_ERROR: enable failed:", err.Error())
		println("SCAN_DONE: 0")
		return
	}

	if err := espradio.Start(); err != nil {
		println("SCAN_ERROR: start failed:", err.Error())
		println("SCAN_DONE: 0")
		return
	}

	// Scan for networks.
	aps, err := espradio.Scan()
	if err != nil {
		println("SCAN_ERROR: scan failed:", err.Error())
		println("SCAN_DONE: 0")
		return
	}

	// Report each network as a machine-readable line.
	// Note: TinyGo's espradio Scan() returns SSID and RSSI but not channel.
	// We output channel=0 as a placeholder to match the shared output format.
	toPrint := len(aps)
	if toPrint > maxPrintedAPs {
		toPrint = maxPrintedAPs
	}
	for i := 0; i < toPrint; i++ {
		ap := aps[i]
		println("AP:", ap.SSID, "rssi="+itoa(ap.RSSI), "ch=0")
	}

	// Report the total count (even if we printed fewer).
	println("SCAN_DONE:", itoa(len(aps)))

	// Keep the firmware alive so the host can observe the console.
	for {
		time.Sleep(time.Second)
	}
}

// itoa converts an int to a string without using strconv (which may not
// be available in all TinyGo configurations).
func itoa(i int) string {
	if i == 0 {
		return "0"
	}
	negative := i < 0
	if negative {
		i = -i
	}
	var buf [20]byte
	pos := len(buf)
	for i > 0 {
		pos--
		buf[pos] = byte('0' + i%10)
		i /= 10
	}
	if negative {
		pos--
		buf[pos] = '-'
	}
	return string(buf[pos:])
}
