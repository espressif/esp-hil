// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 2 single-board HIL example - Wi-Fi scan (ESP32-C3, Rust).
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
// Output goes through esp_println::println! so the lines stay clean for
// the check script's line-anchored regexes.

#![no_std]
#![no_main]

use embassy_executor::Spawner;
use embassy_time::{Duration, Timer};
use esp_backtrace as _;
use esp_hal::clock::CpuClock;
use esp_hal::timer::timg::TimerGroup;
use esp_println::println;

extern crate alloc;

// Creates the app descriptor required by the ESP-IDF bootloader.
// See <https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/app_image_format.html#application-description>
esp_bootloader_esp_idf::esp_app_desc!();

#[esp_rtos::main]
async fn main(_spawner: Spawner) -> ! {
    let config = esp_hal::Config::default().with_cpu_clock(CpuClock::max());
    let peripherals = esp_hal::init(config);

    // The Wi-Fi driver and the scan result list need a heap. Reclaimed
    // memory is what the bootloader used and is free again after boot.
    esp_alloc::heap_allocator!(
        #[esp_hal::ram(reclaimed)]
        size: esp_bootloader_esp_idf::RECLAIMED_MEMORY_SIZE
    );
    esp_alloc::heap_allocator!(size: 48 * 1024);

    // Wi-Fi needs a preemptive scheduler with a timer for its interrupts.
    let timg0 = TimerGroup::new(peripherals.TIMG0);
    esp_rtos::start(timg0.timer0);

    // Create and start the Wi-Fi controller in station mode. The default
    // configuration starts the controller, so a scan can run right away.
    let mut controller = esp_radio::wifi::WifiController::new(peripherals.WIFI, Default::default())
        .expect("failed to initialize the Wi-Fi controller");

    // Scan and report. The result count is capped so a dense environment
    // cannot exhaust the heap.
    let scan_config = esp_radio::wifi::scan::ScanConfig::default().with_max(16);
    match controller.scan_async(&scan_config).await {
        Ok(results) => {
            for ap in results.iter() {
                println!(
                    "AP: {} rssi={} ch={}",
                    ap.ssid.as_str(),
                    ap.signal_strength,
                    ap.channel
                );
            }
            println!("SCAN_DONE: {}", results.len());
        }
        Err(e) => {
            println!("SCAN_ERROR: {:?}", e);
            println!("SCAN_DONE: 0");
        }
    }

    // Keep the firmware alive so the host can observe the console.
    loop {
        Timer::after(Duration::from_secs(1)).await;
    }
}
