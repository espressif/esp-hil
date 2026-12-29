/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* raylib on an ESP-VoCat: the raylib software renderer draws a color bar
 * with a bouncing ball, and the 1.85" ST77916 QSPI round panel (360x360)
 * shows it.
 *
 * The project is self-contained: no BSP, just the raylib component from the
 * ESP Component Registry plus the ST77916 panel driver. The panel wiring is
 * hard-coded for this board (see the LCD_* defines below).
 *
 * Differences from the ESP32-C3-LCDkit variant of this example:
 *
 * 1. Framebuffer format. The VoCat module (ESP32-S3-WROOM-1-N16R16VA) has
 *    16 MB of octal PSRAM, so the RGB565 framebuffer (about 633 KB with the
 *    component's double buffering and depth buffer) goes to PSRAM via
 *    CONFIG_RAYLIB_USE_PSRAM. The C3, which has no PSRAM, has to use RGB332.
 *
 * 2. No pixel conversion in the flush callback. The panel is 16 bpp RGB565,
 *    the same as the framebuffer, so bands go straight to the panel. The
 *    component byte-swaps them (swap_bytes = true) because the ST77916
 *    latches pixels MSB-first and the ESP32-S3 is little-endian.
 *
 * 3. The flush handshake is the same as on the C3: call
 *    esp_raylib_flush_ready() from the panel's on_color_trans_done ISR
 *    callback, or the present task blocks after the first band.
 */

#include <stdio.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st77916.h"

#include "raylib.h"
#include "esp_raylib.h"

#include "disp_init_data.h"

/* Board wiring: ESP-VoCat with a 1.85" ST77916 QSPI round panel.
 * LCD_EN is active low: drive it low to power the panel rail. */
#define LCD_HOST        SPI2_HOST
#define LCD_PCLK        GPIO_NUM_18
#define LCD_DATA0       GPIO_NUM_46
#define LCD_DATA1       GPIO_NUM_13
#define LCD_DATA2       GPIO_NUM_11
#define LCD_DATA3       GPIO_NUM_12
#define LCD_DC          GPIO_NUM_45
#define LCD_CS          GPIO_NUM_14
#define LCD_RST         GPIO_NUM_47
#define LCD_BACKLIGHT   GPIO_NUM_44
#define LCD_EN          GPIO_NUM_9

#define LCD_H_RES       360
#define LCD_V_RES       360
#define LCD_PIXEL_CLOCK (80 * 1000 * 1000)

/* This panel needs display inversion on (INVON), like the C3's GC9A01. */
#define ST77916_INVERT  true

/* The raylib component hands the flush callback a number of rows at a time.
 * 24 rows keeps the SPI transfer small. */
#define LCD_BAND_ROWS   24

static const char *TAG = "hello_raylib";

static esp_lcd_panel_handle_t s_panel;
static esp_raylib_display_handle_t s_display;

/* Signal flush_ready when a color transfer completes. Without this the
 * present task blocks in esp_raylib_wait() after the first band. */
static IRAM_ATTR bool color_trans_done_cb(esp_lcd_panel_io_handle_t io,
                                          esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
    (void)io;
    (void)edata;
    (void)user_ctx;
    esp_raylib_flush_ready(s_display);
    return pdFALSE;
}

/* RGB565 framebuffer -> 16 bpp RGB565 panel: no conversion, the bands go
 * straight out. The component byte-swaps for the panel's MSB-first order
 * (swap_bytes = true in the display config below). */
static void panel_flush(esp_raylib_display_handle_t display, const void *pixels,
                        uint16_t x, uint16_t y, uint16_t w, uint16_t h, void *user_data)
{
    (void)display;
    (void)user_data;
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, x, y, x + w, y + h, pixels));
}

static void raylib_task(void *arg)
{
    (void)arg;

    InitWindow(LCD_H_RES, LCD_V_RES, NULL);
    if (!IsWindowReady()) {
        ESP_LOGE(TAG, "InitWindow failed. Is PSRAM enabled and CONFIG_RAYLIB_USE_PSRAM set?");
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "window ready %dx%d", LCD_H_RES, LCD_V_RES);

    /* The raylib component paces frames inside SwapScreenBuffer() against
     * SetTargetFPS with a watchdog-safe delay loop, so the render loop needs
     * no manual delay. */
    SetTargetFPS(30);

    /* Motion demo: the color bar as a backdrop plus a bouncing ball, so the
     * screen is visibly alive and a stalled render loop is obvious. */
    float bx = 90.0f, by = 90.0f;    /* ball position (px) */
    float vx = 140.0f, vy = -60.0f;  /* ball velocity (px/s) */
    const float gravity = 360.0f;    /* px/s^2 */
    const int ball_r = 20;           /* ball radius (px) */

    uint32_t frames = 0;
    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.1f) dt = 0.1f;  /* clamp after a stall so physics can't jump */

        /* Integrate, then reflect off the round display's inscribed circle
         * (not the square edges) so the ball stays inside the visible area
         * of the circular panel at all times. */
        vy += gravity * dt;
        bx += vx * dt;
        by += vy * dt;

        const float cx = LCD_H_RES / 2.0f;
        const float cy = LCD_V_RES / 2.0f;
        const float r_inner = (LCD_H_RES / 2.0f) - ball_r;
        const float dx = bx - cx;
        const float dy = by - cy;
        const float dist = sqrtf(dx * dx + dy * dy);
        if (dist > r_inner) {
            /* Outward unit normal at the contact point. */
            const float nx = dx / dist;
            const float ny = dy / dist;
            /* Reflect velocity about the normal: v' = v - 2*(v.n)*n. */
            const float dot = vx * nx + vy * ny;
            vx -= 2.0f * dot * nx;
            vy -= 2.0f * dot * ny;
            /* Snap back onto the boundary so we don't re-penetrate next frame. */
            bx = cx + nx * r_inner;
            by = cy + ny * r_inner;
        }

        BeginDrawing();
        ClearBackground(BLACK);
        /* 8-band color bar backdrop, 45px each, left->right: R G B Y C M W K.
         * Explicit pure literals: raylib's named colors are tinted, not pure
         * primaries, which makes them a poor pipeline test. */
        const int bw = LCD_H_RES / 8;
        DrawRectangle(0 * bw, 0, bw, LCD_V_RES, (Color){255,   0,   0, 255}); /* R */
        DrawRectangle(1 * bw, 0, bw, LCD_V_RES, (Color){  0, 255,   0, 255}); /* G */
        DrawRectangle(2 * bw, 0, bw, LCD_V_RES, (Color){  0,   0, 255, 255}); /* B */
        DrawRectangle(3 * bw, 0, bw, LCD_V_RES, (Color){255, 255,   0, 255}); /* Y */
        DrawRectangle(4 * bw, 0, bw, LCD_V_RES, (Color){  0, 255, 255, 255}); /* C */
        DrawRectangle(5 * bw, 0, bw, LCD_V_RES, (Color){255,   0, 255, 255}); /* M */
        DrawRectangle(6 * bw, 0, bw, LCD_V_RES, (Color){255, 255, 255, 255}); /* W */
        DrawRectangle(7 * bw, 0, bw, LCD_V_RES, (Color){  0,   0,   0, 255}); /* K */

        /* Motion overlay: white ball with a black rim, legible on every bar. */
        DrawCircle((int)bx, (int)by, ball_r + 2, BLACK);
        DrawCircle((int)bx, (int)by, ball_r, WHITE);
        EndDrawing();

        frames++;
        if (frames == 1) {
            ESP_LOGI(TAG, "first frame drawn: color bar + bouncing ball");
            printf("MOTION_DRAWN\n");
        }
        if ((frames % 30) == 0) {
            ESP_LOGI(TAG, "frame %lu (%.1f fps)", (unsigned long)frames, GetFPS());
        }
    }

    CloseWindow();
    vTaskDelete(NULL);
}

void app_main(void)
{
    /* QSPI bus: four data lines plus the pixel clock. */
    const spi_bus_config_t bus_config = {
        .sclk_io_num = LCD_PCLK,
        .data0_io_num = LCD_DATA0,
        .data1_io_num = LCD_DATA1,
        .data2_io_num = LCD_DATA2,
        .data3_io_num = LCD_DATA3,
        .max_transfer_sz = LCD_H_RES * LCD_BAND_ROWS * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST, &bus_config, SPI_DMA_CH_AUTO));

    const esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = LCD_DC,
        .cs_gpio_num = LCD_CS,
        .pclk_hz = LCD_PIXEL_CLOCK,
        .lcd_cmd_bits = 32,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
        .flags.quad_mode = true,
    };
    esp_lcd_panel_io_handle_t io = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST,
                                             &io_config, &io));

    st77916_vendor_config_t vendor_config = {
        .init_cmds = disp_init_data,
        .init_cmds_size = sizeof(disp_init_data) / sizeof(disp_init_data[0]),
        .flags = {
            .use_qspi_interface = 1,
        },
    };
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_RST,
        .flags.reset_active_high = 1,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor_config,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st77916(io, &panel_config, &s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));

    /* This module needs display inversion on, like the C3's GC9A01. */
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(s_panel, ST77916_INVERT));

    /* Orientation: this panel scans row 0 as the physical bottom, so the
     * image was upside down (gravity looked "up"). MY=1 puts raylib y=0 at
     * the physical top. MX stays false: the color bar order reads correctly
     * left-to-right, so X needs no mirror. */
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(s_panel, false, true));

    /* Power the panel rail (active low) and turn the backlight on. The BSP
     * drives the backlight with LEDC PWM; a plain GPIO high is enough for
     * this demo. */
    const gpio_config_t en_gpio = {
        .pin_bit_mask = (1ULL << LCD_EN),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&en_gpio));
    gpio_set_level(LCD_EN, 0);

    const gpio_config_t backlight = {
        .pin_bit_mask = (1ULL << LCD_BACKLIGHT),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&backlight));
    gpio_set_level(LCD_BACKLIGHT, 1);
    printf("BACKLIGHT_ON\n");

    const esp_raylib_display_config_t display_cfg = {
        .chunk_rows = LCD_BAND_ROWS,
        .swap_bytes = true,  /* ST77916 latches pixels MSB-first over QSPI */
        .mirror = 0,         /* panel orientation matches the BSP defaults */
        .flush_cb = panel_flush,
    };
    esp_raylib_display_handle_t display = esp_raylib_add_display(&display_cfg);
    ESP_ERROR_CHECK(display != NULL ? ESP_OK : ESP_FAIL);
    s_display = display;

    /* Register the color_trans_done callback so esp_raylib_flush_ready() is
     * called when each DMA transfer completes. Without this the present task
     * blocks in esp_raylib_wait() after the first band. */
    const esp_lcd_panel_io_callbacks_t cbs = {
        .on_color_trans_done = color_trans_done_cb
    };
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(io, &cbs, NULL));

    ESP_ERROR_CHECK(xTaskCreate(raylib_task, "raylib", 24 * 1024, NULL, 5,
                                NULL) == pdPASS ? ESP_OK : ESP_FAIL);
}