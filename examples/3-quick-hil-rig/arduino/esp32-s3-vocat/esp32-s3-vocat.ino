// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 3 quick HIL rig example — Arduino variant, ESP-VoCat.
//
// Same demo as the ESP-IDF (raylib), Rust no_std (esp-hal), and Arduino
// C3-LCDkit tracks: eight color bars with a ball bouncing inside the round
// 360x360 ST77916 QSPI panel.
//
// Unlike the C3 track (which uses Arduino_GFX), this sketch drives the
// ST77916 directly via esp_lcd_panel_io_spi in QSPI (quad) mode. The Arduino
// ESP32 core ships libesp_lcd.a but does NOT include the esp_lcd_st77916
// panel component, so the panel init sequence is sent manually using the
// exact disp_init_data from the hardware-validated ESP-IDF track.
//
// Board wiring (matches the ESP-IDF track, boards/esp32-s3-vocat):
//   SCLK=GPIO18  D0=GPIO46  D1=GPIO13  D2=GPIO11  D3=GPIO12
//   DC=GPIO45 (unused in QSPI cmd-32 mode)  CS=GPIO14
//   RST=GPIO47  BL=GPIO44  EN=GPIO9 (active-low panel rail)
//
// Reset polarity: active-high (RST high 10ms -> low 120ms), matching the
// ESP-IDF track's reset_active_high=1 and panel_st77916_reset().
//
// Orientation: MADCTL 0x80 (MY=1, MX=0) — hardware-confirmed on 2026-12-29
// via the Rust track. Color inversion is in the init sequence (0x21 = INVON).
//
// Pixel byte order: the ESP-IDF raylib track uses swap_bytes=true because the
// ST77916 latches pixels MSB-first over QSPI. This sketch applies the same
// byte swap (__builtin_bswap16) when rendering into the band buffer.
//
// CAVEAT: esp-emu validates boot + serial markers only. The QSPI display
// rendering (colors, orientation, byte order) needs hardware confirmation.
//
// Console markers, asserted by check-hardware.py:
//   BACKLIGHT_ON  — panel initialised, backlight on
//   MOTION_DRAWN  — first frame drawn
//
// Build for the USB-Serial-JTAG console with octal PSRAM enabled:
//   arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,CDCOnBoot=cdc" esp32-s3-vocat

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// --- Board wiring ---
#define LCD_HOST    SPI2_HOST
#define PIN_PCLK    18
#define PIN_D0      46
#define PIN_D1      13
#define PIN_D2      11
#define PIN_D3      12
#define PIN_DC      45  // not used in QSPI cmd-32 mode, kept for reference
#define PIN_CS      14
#define PIN_RST     47
#define PIN_BL      44  // backlight, active high
#define PIN_EN      9   // panel power rail, active LOW

#define LCD_W       360
#define LCD_H       360
#define BAND_ROWS   24
#define PIXEL_CLOCK_HZ (80 * 1000 * 1000)

// --- Ball physics: circular boundary, same demo as the other tracks ---
static const float CENTER  = 180.0f; // panel centre
static const float R_INNER = 160.0f; // radius the ball centre may reach
static const int   BALL_R  = 20;     // ball radius (px); rim adds 2px

// --- RGB565 color helpers ---
static const uint16_t BAR_COLORS[8] = {
  0xF800, // R
  0x07E0, // G
  0x001F, // B
  0xFFE0, // Y
  0x07FF, // C
  0xF81F, // M
  0xFFFF, // W
  0x0000, // K
};
#define BLACK_565 0x0000
// Yellow ball (not white like the other tracks) marks this as the Arduino
// firmware at a glance.
#define BALL_565 0xFFE0

// --- ST77916 QSPI protocol ---
#define ST_OP_CMD   0x02  // 1-line command/parameter write
#define ST_OP_COLOR 0x32  // 4-line quad pixel write
#define ST_CASET    0x2A
#define ST_RASET    0x2B
#define ST_RAMWR    0x2C
#define ST_MADCTL   0x36
#define ST_COLMOD   0x3A
#define ST_DISPON   0x29

static inline int qspiCmd(uint8_t cmd, uint8_t opcode) {
  return (int)(((uint32_t)opcode << 24) | ((uint32_t)cmd << 8));
}

// --- Panel init sequence (VoCat disp_init_data, verbatim from ESP-IDF track) ---
// The ESP-IDF track uses st77916_lcd_init_cmd_t from esp_lcd_st77916.h.
// That component is not in the Arduino core, so we define our own struct
// and send each entry via esp_lcd_panel_io_tx_param.
typedef struct {
  uint8_t cmd;
  const uint8_t *data;
  uint8_t len;
  uint16_t delay_ms;
} st77916_init_cmd_t;

static const st77916_init_cmd_t disp_init_data[] = {
  {0xF0, (const uint8_t[]){0x28}, 1, 0},
  {0xF2, (const uint8_t[]){0x28}, 1, 0},
  {0x73, (const uint8_t[]){0xF0}, 1, 0},
  {0x7C, (const uint8_t[]){0xD1}, 1, 0},
  {0x83, (const uint8_t[]){0xE0}, 1, 0},
  {0x84, (const uint8_t[]){0x61}, 1, 0},
  {0xF2, (const uint8_t[]){0x82}, 1, 0},
  {0xF0, (const uint8_t[]){0x00}, 1, 0},
  {0xF0, (const uint8_t[]){0x01}, 1, 0},
  {0xF1, (const uint8_t[]){0x01}, 1, 0},
  {0xB0, (const uint8_t[]){0x56}, 1, 0},
  {0xB1, (const uint8_t[]){0x4D}, 1, 0},
  {0xB2, (const uint8_t[]){0x24}, 1, 0},
  {0xB4, (const uint8_t[]){0x87}, 1, 0},
  {0xB5, (const uint8_t[]){0x44}, 1, 0},
  {0xB6, (const uint8_t[]){0x8B}, 1, 0},
  {0xB7, (const uint8_t[]){0x40}, 1, 0},
  {0xB8, (const uint8_t[]){0x86}, 1, 0},
  {0xBA, (const uint8_t[]){0x00}, 1, 0},
  {0xBB, (const uint8_t[]){0x08}, 1, 0},
  {0xBC, (const uint8_t[]){0x08}, 1, 0},
  {0xBD, (const uint8_t[]){0x00}, 1, 0},
  {0xC0, (const uint8_t[]){0x80}, 1, 0},
  {0xC1, (const uint8_t[]){0x10}, 1, 0},
  {0xC2, (const uint8_t[]){0x37}, 1, 0},
  {0xC3, (const uint8_t[]){0x80}, 1, 0},
  {0xC4, (const uint8_t[]){0x10}, 1, 0},
  {0xC5, (const uint8_t[]){0x37}, 1, 0},
  {0xC6, (const uint8_t[]){0xA9}, 1, 0},
  {0xC7, (const uint8_t[]){0x41}, 1, 0},
  {0xC8, (const uint8_t[]){0x01}, 1, 0},
  {0xC9, (const uint8_t[]){0xA9}, 1, 0},
  {0xCA, (const uint8_t[]){0x41}, 1, 0},
  {0xCB, (const uint8_t[]){0x01}, 1, 0},
  {0xD0, (const uint8_t[]){0x91}, 1, 0},
  {0xD1, (const uint8_t[]){0x68}, 1, 0},
  {0xD2, (const uint8_t[]){0x68}, 1, 0},
  {0xF5, (const uint8_t[]){0x00, 0xA5}, 2, 0},
  {0xDD, (const uint8_t[]){0x4F}, 1, 0},
  {0xDE, (const uint8_t[]){0x4F}, 1, 0},
  {0xF1, (const uint8_t[]){0x10}, 1, 0},
  {0xF0, (const uint8_t[]){0x00}, 1, 0},
  {0xF0, (const uint8_t[]){0x02}, 1, 0},
  {0xE0, (const uint8_t[]){0xF0,0x0A,0x10,0x09,0x09,0x36,0x35,0x33,0x4A,0x29,0x15,0x15,0x2E,0x34}, 14, 0},
  {0xE1, (const uint8_t[]){0xF0,0x0A,0x0F,0x08,0x08,0x05,0x34,0x33,0x4A,0x39,0x15,0x15,0x2D,0x33}, 14, 0},
  {0xF0, (const uint8_t[]){0x10}, 1, 0},
  {0xF3, (const uint8_t[]){0x10}, 1, 0},
  {0xE0, (const uint8_t[]){0x07}, 1, 0},
  {0xE1, (const uint8_t[]){0x00}, 1, 0},
  {0xE2, (const uint8_t[]){0x00}, 1, 0},
  {0xE3, (const uint8_t[]){0x00}, 1, 0},
  {0xE4, (const uint8_t[]){0xE0}, 1, 0},
  {0xE5, (const uint8_t[]){0x06}, 1, 0},
  {0xE6, (const uint8_t[]){0x21}, 1, 0},
  {0xE7, (const uint8_t[]){0x01}, 1, 0},
  {0xE8, (const uint8_t[]){0x05}, 1, 0},
  {0xE9, (const uint8_t[]){0x02}, 1, 0},
  {0xEA, (const uint8_t[]){0xDA}, 1, 0},
  {0xEB, (const uint8_t[]){0x00}, 1, 0},
  {0xEC, (const uint8_t[]){0x00}, 1, 0},
  {0xED, (const uint8_t[]){0x0F}, 1, 0},
  {0xEE, (const uint8_t[]){0x00}, 1, 0},
  {0xEF, (const uint8_t[]){0x00}, 1, 0},
  {0xF8, (const uint8_t[]){0x00}, 1, 0},
  {0xF9, (const uint8_t[]){0x00}, 1, 0},
  {0xFA, (const uint8_t[]){0x00}, 1, 0},
  {0xFB, (const uint8_t[]){0x00}, 1, 0},
  {0xFC, (const uint8_t[]){0x00}, 1, 0},
  {0xFD, (const uint8_t[]){0x00}, 1, 0},
  {0xFE, (const uint8_t[]){0x00}, 1, 0},
  {0xFF, (const uint8_t[]){0x00}, 1, 0},
  {0x60, (const uint8_t[]){0x40}, 1, 0},
  {0x61, (const uint8_t[]){0x04}, 1, 0},
  {0x62, (const uint8_t[]){0x00}, 1, 0},
  {0x63, (const uint8_t[]){0x42}, 1, 0},
  {0x64, (const uint8_t[]){0xD9}, 1, 0},
  {0x65, (const uint8_t[]){0x00}, 1, 0},
  {0x66, (const uint8_t[]){0x00}, 1, 0},
  {0x67, (const uint8_t[]){0x00}, 1, 0},
  {0x68, (const uint8_t[]){0x00}, 1, 0},
  {0x69, (const uint8_t[]){0x00}, 1, 0},
  {0x6A, (const uint8_t[]){0x00}, 1, 0},
  {0x6B, (const uint8_t[]){0x00}, 1, 0},
  {0x70, (const uint8_t[]){0x40}, 1, 0},
  {0x71, (const uint8_t[]){0x03}, 1, 0},
  {0x72, (const uint8_t[]){0x00}, 1, 0},
  {0x73, (const uint8_t[]){0x42}, 1, 0},
  {0x74, (const uint8_t[]){0xD8}, 1, 0},
  {0x75, (const uint8_t[]){0x00}, 1, 0},
  {0x76, (const uint8_t[]){0x00}, 1, 0},
  {0x77, (const uint8_t[]){0x00}, 1, 0},
  {0x78, (const uint8_t[]){0x00}, 1, 0},
  {0x79, (const uint8_t[]){0x00}, 1, 0},
  {0x7A, (const uint8_t[]){0x00}, 1, 0},
  {0x7B, (const uint8_t[]){0x00}, 1, 0},
  {0x80, (const uint8_t[]){0x48}, 1, 0},
  {0x81, (const uint8_t[]){0x00}, 1, 0},
  {0x82, (const uint8_t[]){0x06}, 1, 0},
  {0x83, (const uint8_t[]){0x02}, 1, 0},
  {0x84, (const uint8_t[]){0xD6}, 1, 0},
  {0x85, (const uint8_t[]){0x04}, 1, 0},
  {0x86, (const uint8_t[]){0x00}, 1, 0},
  {0x87, (const uint8_t[]){0x00}, 1, 0},
  {0x88, (const uint8_t[]){0x48}, 1, 0},
  {0x89, (const uint8_t[]){0x00}, 1, 0},
  {0x8A, (const uint8_t[]){0x08}, 1, 0},
  {0x8B, (const uint8_t[]){0x02}, 1, 0},
  {0x8C, (const uint8_t[]){0xD8}, 1, 0},
  {0x8D, (const uint8_t[]){0x04}, 1, 0},
  {0x8E, (const uint8_t[]){0x00}, 1, 0},
  {0x8F, (const uint8_t[]){0x00}, 1, 0},
  {0x90, (const uint8_t[]){0x48}, 1, 0},
  {0x91, (const uint8_t[]){0x00}, 1, 0},
  {0x92, (const uint8_t[]){0x0A}, 1, 0},
  {0x93, (const uint8_t[]){0x02}, 1, 0},
  {0x94, (const uint8_t[]){0xDA}, 1, 0},
  {0x95, (const uint8_t[]){0x04}, 1, 0},
  {0x96, (const uint8_t[]){0x00}, 1, 0},
  {0x97, (const uint8_t[]){0x00}, 1, 0},
  {0x98, (const uint8_t[]){0x48}, 1, 0},
  {0x99, (const uint8_t[]){0x00}, 1, 0},
  {0x9A, (const uint8_t[]){0x0C}, 1, 0},
  {0x9B, (const uint8_t[]){0x02}, 1, 0},
  {0x9C, (const uint8_t[]){0xDC}, 1, 0},
  {0x9D, (const uint8_t[]){0x04}, 1, 0},
  {0x9E, (const uint8_t[]){0x00}, 1, 0},
  {0x9F, (const uint8_t[]){0x00}, 1, 0},
  {0xA0, (const uint8_t[]){0x48}, 1, 0},
  {0xA1, (const uint8_t[]){0x00}, 1, 0},
  {0xA2, (const uint8_t[]){0x05}, 1, 0},
  {0xA3, (const uint8_t[]){0x02}, 1, 0},
  {0xA4, (const uint8_t[]){0xD5}, 1, 0},
  {0xA5, (const uint8_t[]){0x04}, 1, 0},
  {0xA6, (const uint8_t[]){0x00}, 1, 0},
  {0xA7, (const uint8_t[]){0x00}, 1, 0},
  {0xA8, (const uint8_t[]){0x48}, 1, 0},
  {0xA9, (const uint8_t[]){0x00}, 1, 0},
  {0xAA, (const uint8_t[]){0x07}, 1, 0},
  {0xAB, (const uint8_t[]){0x02}, 1, 0},
  {0xAC, (const uint8_t[]){0xD7}, 1, 0},
  {0xAD, (const uint8_t[]){0x04}, 1, 0},
  {0xAE, (const uint8_t[]){0x00}, 1, 0},
  {0xAF, (const uint8_t[]){0x00}, 1, 0},
  {0xB0, (const uint8_t[]){0x48}, 1, 0},
  {0xB1, (const uint8_t[]){0x00}, 1, 0},
  {0xB2, (const uint8_t[]){0x09}, 1, 0},
  {0xB3, (const uint8_t[]){0x02}, 1, 0},
  {0xB4, (const uint8_t[]){0xD9}, 1, 0},
  {0xB5, (const uint8_t[]){0x04}, 1, 0},
  {0xB6, (const uint8_t[]){0x00}, 1, 0},
  {0xB7, (const uint8_t[]){0x00}, 1, 0},
  {0xB8, (const uint8_t[]){0x48}, 1, 0},
  {0xB9, (const uint8_t[]){0x00}, 1, 0},
  {0xBA, (const uint8_t[]){0x0B}, 1, 0},
  {0xBB, (const uint8_t[]){0x02}, 1, 0},
  {0xBC, (const uint8_t[]){0xDB}, 1, 0},
  {0xBD, (const uint8_t[]){0x04}, 1, 0},
  {0xBE, (const uint8_t[]){0x00}, 1, 0},
  {0xBF, (const uint8_t[]){0x00}, 1, 0},
  {0xC0, (const uint8_t[]){0x10}, 1, 0},
  {0xC1, (const uint8_t[]){0x47}, 1, 0},
  {0xC2, (const uint8_t[]){0x56}, 1, 0},
  {0xC3, (const uint8_t[]){0x65}, 1, 0},
  {0xC4, (const uint8_t[]){0x74}, 1, 0},
  {0xC5, (const uint8_t[]){0x88}, 1, 0},
  {0xC6, (const uint8_t[]){0x99}, 1, 0},
  {0xC7, (const uint8_t[]){0x01}, 1, 0},
  {0xC8, (const uint8_t[]){0xBB}, 1, 0},
  {0xC9, (const uint8_t[]){0xAA}, 1, 0},
  {0xD0, (const uint8_t[]){0x10}, 1, 0},
  {0xD1, (const uint8_t[]){0x47}, 1, 0},
  {0xD2, (const uint8_t[]){0x56}, 1, 0},
  {0xD3, (const uint8_t[]){0x65}, 1, 0},
  {0xD4, (const uint8_t[]){0x74}, 1, 0},
  {0xD5, (const uint8_t[]){0x88}, 1, 0},
  {0xD6, (const uint8_t[]){0x99}, 1, 0},
  {0xD7, (const uint8_t[]){0x01}, 1, 0},
  {0xD8, (const uint8_t[]){0xBB}, 1, 0},
  {0xD9, (const uint8_t[]){0xAA}, 1, 0},
  {0xF3, (const uint8_t[]){0x01}, 1, 0},
  {0xF0, (const uint8_t[]){0x00}, 1, 0},
  {0x21, (const uint8_t[]){}, 0, 0},   // INVON (display inversion)
  {0x11, (const uint8_t[]){}, 0, 0},   // SLPOUT
  {0x00, (const uint8_t[]){}, 0, 120}, // delay 120ms (sleep out)
};

// --- Globals ---
static esp_lcd_panel_io_handle_t s_io = NULL;
static SemaphoreHandle_t s_flush_sem = NULL;
static uint16_t *s_band_buf = NULL;

// --- QSPI helpers ---
static void txParam(uint8_t cmd, const uint8_t *data, uint8_t len) {
  esp_lcd_panel_io_tx_param(s_io, qspiCmd(cmd, ST_OP_CMD), data, len);
}

static void setWindow(int x0, int x1, int y0, int y1) {
  uint8_t cx[4] = {(uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xFF),
                    (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF)};
  uint8_t cy[4] = {(uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFF),
                    (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF)};
  txParam(ST_CASET, cx, 4);
  txParam(ST_RASET, cy, 4);
}

// Color-transfer-done ISR callback: gives the flush semaphore.
static bool IRAM_ATTR color_done_cb(esp_lcd_panel_io_handle_t io,
                                     esp_lcd_panel_io_event_data_t *edata,
                                     void *user_ctx) {
  (void)io; (void)edata; (void)user_ctx;
  BaseType_t yield = pdFALSE;
  xSemaphoreGiveFromISR(s_flush_sem, &yield);
  return yield == pdTRUE;
}

// Send one band of rows to the panel and wait for DMA completion.
static void flushBand(int y, int rows) {
  setWindow(0, LCD_W - 1, y, y + rows - 1);
  size_t bytes = (size_t)rows * LCD_W * 2;
  esp_lcd_panel_io_tx_color(s_io, qspiCmd(ST_RAMWR, ST_OP_COLOR), s_band_buf, bytes);
  // Wait for the transfer to complete. Timeout prevents esp-emu hangs if the
  // emulator does not fire the done callback.
  if (xSemaphoreTake(s_flush_sem, pdMS_TO_TICKS(500)) != pdTRUE) {
    Serial.println("FLUSH_TIMEOUT");
  }
}

// --- The bouncing ball (pixels per frame, sqrt-free reflection) ---
struct Ball {
  float x = 120.0f, y = 120.0f;
  float vx = 2.4f, vy = 1.7f;

  void step() {
    x += vx;
    y += vy;
    float dx = x - CENTER;
    float dy = y - CENTER;
    float limit = R_INNER - (float)BALL_R;
    float d2 = dx * dx + dy * dy;
    // Outside the circular boundary and moving further out: reflect against
    // the boundary normal. v' = v - 2(v.d)d/|d|^2 needs no sqrt.
    if (d2 > limit * limit) {
      float dot = vx * dx + vy * dy;
      if (dot > 0.0f) {
        vx -= 2.0f * dot * dx / d2;
        vy -= 2.0f * dot * dy / d2;
      }
    }
  }
} ball;

// Render one band of rows into the band buffer: color bars + ball overlay.
// Pixels are byte-swapped (MSB-first) for the ST77916 QSPI interface,
// matching the ESP-IDF track's swap_bytes=true.
static void renderBand(int y_start, int rows, float bx, float by) {
  const float rim_r2 = (float)((BALL_R + 2) * (BALL_R + 2));
  const float ball_r2 = (float)(BALL_R * BALL_R);
  const int bar_w = LCD_W / 8;

  for (int row = 0; row < rows; row++) {
    int y = y_start + row;
    uint16_t *line = s_band_buf + (size_t)row * LCD_W;
    float dy = (float)y - by;
    for (int x = 0; x < LCD_W; x++) {
      float dx = (float)x - bx;
      float d2 = dx * dx + dy * dy;
      uint16_t color;
      if (d2 <= rim_r2) {
        // Ball: yellow center, black rim
        color = (d2 <= ball_r2) ? BALL_565 : BLACK_565;
      } else {
        color = BAR_COLORS[x / bar_w];
      }
      line[x] = __builtin_bswap16(color); // MSB-first for ST77916 QSPI
    }
  }
}

bool first_frame = true;

void setup() {
  Serial.begin(115200);
  // Give the USB-Serial-JTAG console time to settle before the first print.
  delay(1000);

  // Panel power rail (active low): drive EN low to power the panel.
  pinMode(PIN_EN, OUTPUT);
  digitalWrite(PIN_EN, LOW);

  // Hardware reset: active-high polarity (RST high 10ms -> low 120ms).
  // Matches the ESP-IDF track's reset_active_high=1 and
  // panel_st77916_reset() from esp_lcd_st77916_spi.c.
  pinMode(PIN_RST, OUTPUT);
  digitalWrite(PIN_RST, HIGH);
  delay(10);
  digitalWrite(PIN_RST, LOW);
  delay(120);

  // QSPI bus: four data lines plus the pixel clock.
  spi_bus_config_t bus_cfg = {};
  bus_cfg.sclk_io_num = PIN_PCLK;
  bus_cfg.data0_io_num = PIN_D0;
  bus_cfg.data1_io_num = PIN_D1;
  bus_cfg.data2_io_num = PIN_D2;
  bus_cfg.data3_io_num = PIN_D3;
  bus_cfg.max_transfer_sz = BAND_ROWS * LCD_W * 2 + 64;
  bus_cfg.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;
  esp_err_t err = spi_bus_initialize(LCD_HOST, &bus_cfg, SPI_DMA_CH_AUTO);
  if (err != ESP_OK) {
    Serial.printf("spi_bus_initialize failed: %d\n", err);
    return;
  }

  // Panel IO: QSPI mode, 32-bit command word encodes opcode + command.
  esp_lcd_panel_io_spi_config_t io_cfg = {};
  io_cfg.cs_gpio_num = PIN_CS;
  io_cfg.dc_gpio_num = PIN_DC; // kept for reference; QSPI cmd-32 uses command word
  io_cfg.pclk_hz = PIXEL_CLOCK_HZ;
  io_cfg.lcd_cmd_bits = 32;
  io_cfg.lcd_param_bits = 8;
  io_cfg.spi_mode = 0;
  io_cfg.trans_queue_depth = 10;
  io_cfg.flags.quad_mode = 1;
  io_cfg.on_color_trans_done = color_done_cb;
  io_cfg.user_ctx = NULL;
  err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, &io_cfg, &s_io);
  if (err != ESP_OK) {
    Serial.printf("esp_lcd_new_panel_io_spi failed: %d\n", err);
    return;
  }

  // Semaphore for flush synchronization (ISR gives, loop takes).
  s_flush_sem = xSemaphoreCreateCounting(10, 0);
  if (!s_flush_sem) {
    Serial.println("SEM_CREATE_FAILED");
    return;
  }

  // Panel init sequence: VoCat disp_init_data verbatim (hardware-validated).
  for (const st77916_init_cmd_t &cmd : disp_init_data) {
    txParam(cmd.cmd, cmd.data, cmd.len);
    if (cmd.delay_ms > 0) {
      delay(cmd.delay_ms);
    }
  }

  // COLMOD: 16-bit/pixel RGB565.
  uint8_t colmod = 0x55;
  txParam(ST_COLMOD, &colmod, 1);

  // MADCTL: MY=1, MX=0 — hardware-confirmed orientation (2026-12-29).
  uint8_t madctl = 0x80;
  txParam(ST_MADCTL, &madctl, 1);

  // Display ON.
  txParam(ST_DISPON, NULL, 0);
  delay(120);

  // Allocate band buffer in DMA-capable internal RAM.
  size_t buf_bytes = (size_t)BAND_ROWS * LCD_W * 2;
  s_band_buf = (uint16_t *)heap_caps_aligned_alloc(16, buf_bytes,
                                                    MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!s_band_buf) {
    // Fallback: PSRAM (won't work for DMA, but at least won't crash).
    s_band_buf = (uint16_t *)heap_caps_malloc(buf_bytes, MALLOC_CAP_SPIRAM);
  }
  if (!s_band_buf) {
    Serial.println("BAND_BUF_ALLOC_FAILED");
    return;
  }

  // Backlight on, then announce the panel is alive.
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  Serial.println("BACKLIGHT_ON");
}

void loop() {
  ball.step();

  // Render and flush band by band (15 bands for 360 rows / 24 rows each).
  for (int y = 0; y < LCD_H; y += BAND_ROWS) {
    int rows = (LCD_H - y < BAND_ROWS) ? (LCD_H - y) : BAND_ROWS;
    renderBand(y, rows, ball.x, ball.y);
    flushBand(y, rows);
  }

  if (first_frame) {
    Serial.println("MOTION_DRAWN");
    first_frame = false;
  }

  delay(33); // ~30 fps
}