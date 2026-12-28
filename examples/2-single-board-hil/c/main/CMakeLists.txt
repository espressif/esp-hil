# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0

idf_component_register(SRCS "wifi_scan_main.c"
                       PRIV_REQUIRES esp_wifi nvs_flash esp_event
                       INCLUDE_DIRS "")