// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 3 quick HIL rig example — Arduino variant, ESP32-C3-LCDkit.
//
// Same demo as the ESP-IDF (raylib) and Rust no_std (esp-hal) tracks: eight
// color bars with a ball bouncing inside the round 240x240 GC9A01 panel. The
// scene is drawn straight to the panel over SPI with Arduino_GFX.
//
// Board wiring (matches the ESP-IDF track, boards/esp32-c3-lcdkit):
//   MOSI=GPIO0  SCK=GPIO1  DC=GPIO2  CS=GPIO7  RST=NC (not wired)  BL=GPIO5
//
// The panel needs no reset pin on this module; Arduino_GFX is told RST is
// undefined so it skips the reset pulse (same as the ESP-IDF track).
//
// Orientation / inversion match the hardware-validated ESP-IDF config:
//   rotation 2  -> MADCTL MX+MY (mirror both axes)
//   ips = true  -> color inversion on (GC9A01_INVERT)
//
// Console markers, asserted by check-hardware.py:
//   BACKLIGHT_ON  — panel initialised, backlight on
//   MOTION_DRAWN  — first frame drawn
//
// Build for the USB-Serial-JTAG console with "CDC On Boot" enabled so Serial
// maps to the same USB port the rig uses:
//   arduino-cli compile --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc" esp32-c3-lcdkit

#include <Arduino_GFX_Library.h>

// --- Board wiring ---
#define PIN_MOSI 0
#define PIN_SCK  1
#define PIN_DC   2
#define PIN_CS   7
#define PIN_BL   5  // backlight, active high

// --- Panel geometry ---
#define LCD_W 240
#define LCD_H 240

// --- Ball physics: circular boundary, same demo as the other tracks ---
const float CENTER  = 120.0f; // panel centre
const float R_INNER = 106.0f; // radius the ball centre may reach
const int   BALL_R  = 10;     // ball radius (px); rim adds 2px

// SPI bus (FSPI on the C3) + GC9A01 panel. RST is not wired on this module,
// so it is left undefined; rotation 2 = MX+MY, ips = true = inversion.
Arduino_ESP32SPI *bus = new Arduino_ESP32SPI(PIN_DC, PIN_CS, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED);
Arduino_GC9A01 *gfx = new Arduino_GC9A01(bus, GFX_NOT_DEFINED, 2, true);

// Eight vertical bars, same order as the ESP-IDF example (R G B Y C M W K).
// Declared after gfx so color565() is called on a constructed object.
const uint16_t BAR_COLORS[8] = {
  gfx->color565(255,   0,   0), // R
  gfx->color565(  0, 255,   0), // G
  gfx->color565(  0,   0, 255), // B
  gfx->color565(255, 255,   0), // Y
  gfx->color565(  0, 255, 255), // C
  gfx->color565(255,   0, 255), // M
  gfx->color565(255, 255, 255), // W
  gfx->color565(  0,   0,   0), // K
};

// --- The bouncing ball (pixels per frame, sqrt-free reflection) ---
struct Ball {
  float x = 80.0f, y = 80.0f;
  float vx = 1.6f, vy = 1.1f;

  void step() {
    x += vx;
    y += vy;
    float dx = x - CENTER;
    float dy = y - CENTER;
    float limit = R_INNER - BALL_R;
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

bool first_frame = true;

void setup() {
  Serial.begin(115200);
  // Give the USB-Serial-JTAG console time to settle before the first print.
  delay(1000);

  gfx->begin();

  // Backlight on, then announce the panel is alive.
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  Serial.println("BACKLIGHT_ON");
}

void loop() {
  // 8-band color bar backdrop (static, redrawn each frame for simplicity).
  int bar_w = LCD_W / 8;
  for (int i = 0; i < 8; i++) {
    gfx->fillRect(i * bar_w, 0, bar_w, LCD_H, BAR_COLORS[i]);
  }

  // Motion overlay: yellow ball with a black rim, legible on every bar.
  // Yellow (not white like the other tracks) marks this as the Arduino
  // firmware at a glance.
  ball.step();
  gfx->fillCircle((int)ball.x, (int)ball.y, BALL_R + 2, gfx->color565(0, 0, 0));
  gfx->fillCircle((int)ball.x, (int)ball.y, BALL_R, gfx->color565(255, 255, 0));

  if (first_frame) {
    Serial.println("MOTION_DRAWN");
    first_frame = false;
  }

  delay(33); // ~30 fps
}