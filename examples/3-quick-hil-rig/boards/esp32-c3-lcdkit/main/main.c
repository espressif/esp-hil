/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* raylib on an ESP32-C3-LCDkit: the raylib software renderer draws a color
 * bar with a bouncing ball, and the GC9A01 panel shows it.
 *
 * The project is self-contained: no BSP, just the raylib component from the
 * ESP Component Registry plus the GC9A01 panel driver. The panel wiring is
 * hard-coded for this board (see the LCD_* defines below).
 *
 * Three things make this work on a chip without PSRAM, and each one is a
 * trap you would otherwise hit:
 *
 * 1. Framebuffer format. The raylib component needs color + back-color +
 *    depth buffers at InitWindow(). On this chip that is 288 KB for RGB565
 *    (too much) but only 172.8 KB for RGB332 (fits). sdkconfig.defaults
 *    selects CONFIG_RAYLIB_FRAMEBUFFER_FORMAT_RGB332. If InitWindow() ever
 *    fails silently, check this first: the component's log support is off,
 *    so a failed window init just exits.
 *
 * 2. Flush handshake. The raylib component pushes bands to your flush
 *    callback and then waits for esp_raylib_flush_ready(). You must call it
 *    from the panel's on_color_trans_done ISR callback, or the present task
 *    blocks after the first band and the screen never fills.
 *
 * 3. Pixel format. The GC9A01 driver only speaks 16 or 24 bpp, so the flush
 *    callback expands RGB332 to RGB565 by bit replication and byte-swaps,
 *    because the panel latches pixels MSB-first over SPI.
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
#include "esp_lcd_gc9a01.h"

#include "raylib.h"
#include "esp_raylib.h"

/* Board wiring: ESP32-C3-LCDkit with a 1.28" GC9A01 round panel.
 * The module has no reset pin wired, so RST is NC. */
#define LCD_HOST        SPI2_HOST
#define LCD_MOSI        GPIO_NUM_0
#define LCD_PCLK        GPIO_NUM_1
#define LCD_DC          GPIO_NUM_2
#define LCD_CS          GPIO_NUM_7
#define LCD_RST         GPIO_NUM_NC
#define LCD_BACKLIGHT   GPIO_NUM_5

#define LCD_H_RES       240
#define LCD_V_RES       240
#define LCD_PIXEL_CLOCK (40 * 1000 * 1000)

/* This module needs display inversion on (INVON), otherwise colors show as
 * their complements (red looks cyan, black looks white). */
#define GC9A01_INVERT   true

/* The raylib component hands the flush callback a number of rows at a time.
 * 24 rows keeps the SPI transfer small and the conversion buffer tiny. */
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

/* Expand RGB332 (1 byte/px) to RGB565 (2 bytes/px) for the GC9A01 panel.
 * The panel only supports 16bpp or 24bpp, so the RGB332 framebuffer must be
 * converted before it goes out over SPI. */
static void rgb332_to_rgb565(const uint8_t *src, uint16_t *dst, size_t pixel_count)
{
    for (size_t i = 0; i < pixel_count; i++) {
        uint8_t rgb332 = src[i];
        uint8_t r3 = (rgb332 >> 5) & 0x07;  /* 3 bits red */
        uint8_t g3 = (rgb332 >> 2) & 0x07;  /* 3 bits green */
        uint8_t b2 = rgb332 & 0x03;         /* 2 bits blue */

        /* Expand by bit replication: 3->5, 3->6, 2->5 bits. */
        uint8_t r5 = (r3 << 2) | (r3 >> 1);
        uint8_t g6 = (g3 << 3) | g3;
        uint8_t b5 = (b2 << 3) | (b2 << 1);

        /* The GC9A01 latches 16-bit pixels MSB-first over SPI. The ESP32-C3
         * is little-endian, so a plain uint16_t would put the low byte on the
         * wire first. Byte-swap so the high byte (RRRRRGGG) goes out first. */
        dst[i] = __builtin_bswap16((r5 << 11) | (g6 << 5) | b5);
    }
}

/* Static buffer for the RGB565 conversion. Max band: 240 * 24 * 2 bytes. */
#define MAX_BAND_PIXELS (LCD_H_RES * LCD_BAND_ROWS)
static uint16_t s_rgb565_buf[MAX_BAND_PIXELS];

static void panel_flush(esp_raylib_display_handle_t display, const void *pixels,
                        uint16_t x, uint16_t y, uint16_t w, uint16_t h, void *user_data)
{
    (void)display;
    (void)user_data;

    size_t pixel_count = (size_t)w * h;
    if (pixel_count > MAX_BAND_PIXELS) {
        ESP_LOGE(TAG, "band too large: %zu pixels", pixel_count);
        return;
    }
    rgb332_to_rgb565((const uint8_t *)pixels, s_rgb565_buf, pixel_count);
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, x, y, x + w, y + h, s_rgb565_buf));
}

static void raylib_task(void *arg)
{
    (void)arg;

    InitWindow(LCD_H_RES, LCD_V_RES, NULL);
    if (!IsWindowReady()) {
        ESP_LOGE(TAG, "InitWindow failed. Is CONFIG_RAYLIB_FRAMEBUFFER_FORMAT_RGB332 set?");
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
    float bx = 60.0f, by = 60.0f;    /* ball position (px) */
    float vx = 95.0f, vy = -40.0f;   /* ball velocity (px/s) */
    const float gravity = 240.0f;    /* px/s^2 */
    const int ball_r = 14;           /* ball radius (px) */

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
        /* 8-band color bar backdrop, 30px each, left->right: R G B Y C M W K.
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
    const spi_bus_config_t bus_config = {
        .mosi_io_num = LCD_MOSI,
        .sclk_io_num = LCD_PCLK,
        /* unused pins must be -1: a zeroed field is a valid GPIO */
        .miso_io_num = GPIO_NUM_NC,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = LCD_H_RES * LCD_BAND_ROWS * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST, &bus_config, SPI_DMA_CH_AUTO));

    const esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = LCD_CS,
        .dc_gpio_num = LCD_DC,
        .pclk_hz = LCD_PIXEL_CLOCK,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    esp_lcd_panel_io_handle_t io = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST,
                                             &io_config, &io));

    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_gc9a01(io, &panel_config, &s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));

    /* Orientation fixes for this module, both confirmed on real hardware:
     * inversion, and MADCTL mirroring on both axes. Without MX the image is
     * mirrored left-right; without MY it is upside down (gravity looks "up"). */
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(s_panel, GC9A01_INVERT));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(s_panel, true, true));

    const gpio_config_t backlight = {
        .pin_bit_mask = (1ULL << LCD_BACKLIGHT),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&backlight));
    gpio_set_level(LCD_BACKLIGHT, 1);
    printf("BACKLIGHT_ON\n");

    const esp_raylib_display_config_t display_cfg = {
        .chunk_rows = LCD_BAND_ROWS,
        /* The component only byte-swaps an RGB565 framebuffer. This board
         * renders RGB332 and byte-swaps by hand in rgb332_to_rgb565(), so
         * leave the component's swap off (it would warn that it is ignored). */
        .swap_bytes = false,
        .mirror = 0,  /* orientation is fixed in panel hardware above */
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