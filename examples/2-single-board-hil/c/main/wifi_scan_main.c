/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

// ESP-HIL Level 2 single-board HIL example - Wi-Fi scan (ESP32-C3).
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

#include <stdio.h>
#include <stdlib.h>
#include "esp_check.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "nvs_flash.h"

// The records are heap-allocated, so this cap only bounds how many
// networks get printed, not the stack.
#define MAX_PRINTED_APS 32

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base != WIFI_EVENT) {
        return;
    }

    if (event_id == WIFI_EVENT_STA_START) {
        // The radio is up. Kick off a non-blocking scan of all channels;
        // the results arrive as a WIFI_EVENT_SCAN_DONE event.
        wifi_scan_config_t scan_config = {
            .ssid = NULL,
            .bssid = NULL,
            .channel = 0,
            .show_hidden = true,
        };
        ESP_ERROR_CHECK(esp_wifi_scan_start(&scan_config, false));
    } else if (event_id == WIFI_EVENT_SCAN_DONE) {
        uint16_t ap_count = 0;
        ESP_ERROR_CHECK(esp_wifi_scan_get_ap_num(&ap_count));

        printf("SCAN_BEGIN: %u\n", ap_count);
        uint16_t to_read = ap_count > MAX_PRINTED_APS ? MAX_PRINTED_APS : ap_count;
        if (to_read > 0) {
            wifi_ap_record_t *records = calloc(to_read, sizeof(wifi_ap_record_t));
            if (records == NULL) {
                ESP_LOGE("wifi_scan", "out of memory");
                return;
            }
            ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&to_read, records));
            for (uint16_t i = 0; i < to_read; i++) {
                printf("AP: %s rssi=%d ch=%d\n",
                       records[i].ssid, records[i].rssi, records[i].primary);
            }
            free(records);
        }
        printf("SCAN_DONE: %u\n", ap_count);
    }
}

void app_main(void)
{
    // Wi-Fi calibration data lives in NVS; initialise it first.
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    // Scan-only firmware: keep the WiFi configuration in RAM, not NVS.
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    // The scan starts from the WIFI_EVENT_STA_START event handler.
}