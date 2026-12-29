// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

//! Level 3 HIL rig example — Rust no_std variant, ESP-VoCat (ESP32-S3).
//!
//! Same demo as the ESP-IDF version of this example: eight color bars with
//! a ball bouncing inside the round 360x360 ST77916 panel. The scene is
//! drawn into the controller framebuffer (octal PSRAM, via the `esp-vocat`
//! board crate) and the changed rows are streamed over QSPI each frame.
//!
//! Console markers, asserted by `check-hardware.py`:
//!   BACKLIGHT_ON  — panel initialised, backlight on
//!   MOTION_DRAWN  — first frame reached the panel

#![no_std]
#![no_main]

extern crate alloc;

// ESP-IDF app descriptor required by newer espflash.
esp_bootloader_esp_idf::esp_app_desc!();

use embassy_executor::Spawner;
use embassy_time::{Duration, Timer};
use embedded_graphics::{
    pixelcolor::Rgb565,
    prelude::*,
    primitives::{Circle, PrimitiveStyle, Rectangle},
};
// Links esp-backtrace's panic handler (message + backtrace) into the binary.
use esp_backtrace as _;
use esp_println::println;
use esp_vocat::board;
use esp_vocat::display::{Backlight, FrameBuffer, Lcd};
use log::warn;

// --- Panel geometry ---
const LCD_W: i32 = 360;
const LCD_H: i32 = 360;

// --- Ball physics: circular boundary, same demo as the ESP-IDF example ---
const CENTER: f32 = 180.0; // panel centre
const R_INNER: f32 = 160.0; // radius the ball centre may reach
const BALL_R: u32 = 20;

// Eight vertical bars, same order as the ESP-IDF example (R G B Y C M W K).
// RGB565 bit widths: 5 / 6 / 5.
const BARS: [(u8, u8, u8); 8] = [
    (31, 0, 0),   // R
    (0, 63, 0),   // G
    (0, 0, 31),   // B
    (31, 63, 0),  // Y
    (0, 63, 31),  // C
    (31, 0, 31),  // M
    (31, 63, 31), // W
    (0, 0, 0),    // K
];

/// The bouncing ball. Position and velocity are pixels per frame; the
/// reflection below needs no sqrt (see `step`).
struct Ball {
    x: f32,
    y: f32,
    vx: f32,
    vy: f32,
}

impl Ball {
    fn new() -> Self {
        Self {
            x: 120.0,
            y: 120.0,
            vx: 2.4,
            vy: 1.7,
        }
    }

    fn step(&mut self) {
        self.x += self.vx;
        self.y += self.vy;

        let dx = self.x - CENTER;
        let dy = self.y - CENTER;
        let limit = R_INNER - BALL_R as f32;
        let d2 = dx * dx + dy * dy;

        // Outside the circular boundary and moving further out: reflect the
        // velocity against the boundary normal n = d/|d|. With
        // v' = v - 2(v.n)n and n = d/|d|, the |d|^2 cancels, so no sqrt:
        //   v' = v - 2(v.d)d / |d|^2
        if d2 > limit * limit {
            let dot = self.vx * dx + self.vy * dy;
            if dot > 0.0 {
                self.vx -= 2.0 * dot * dx / d2;
                self.vy -= 2.0 * dot * dy / d2;
            }
        }
    }
}

/// Draw one frame: color bars, then the ball on top.
fn draw_scene(fb: &mut FrameBuffer, ball: &Ball) {
    fb.clear(Rgb565::BLACK).unwrap();

    let bar_w = LCD_W / 8;
    for (i, &(r, g, b)) in BARS.iter().enumerate() {
        Rectangle::new(
            Point::new(i as i32 * bar_w, 0),
            Size::new(bar_w as u32, LCD_H as u32),
        )
        .into_styled(PrimitiveStyle::with_fill(Rgb565::new(r, g, b)))
        .draw(fb)
        .unwrap();
    }

    // White ball with a black rim, same as the ESP-IDF track: legible on
    // every color bar, and the rim marks the ball's boundary.
    Circle::new(Point::new(ball.x as i32, ball.y as i32), BALL_R + 2)
        .into_styled(PrimitiveStyle::with_fill(Rgb565::BLACK))
        .draw(fb)
        .unwrap();
    Circle::new(Point::new(ball.x as i32, ball.y as i32), BALL_R)
        .into_styled(PrimitiveStyle::with_fill(Rgb565::WHITE))
        .draw(fb)
        .unwrap();
}

#[esp_rtos::main]
async fn main(_spawner: Spawner) -> ! {
    let peripherals = board::init();
    esp_println::logger::init_logger_from_env();

    // Heap: all of the octal PSRAM, which holds the 253 KiB framebuffer.
    let psram = board::psram(peripherals.PSRAM);
    esp_alloc::psram_allocator!(&psram);

    // Embassy timer for `embassy_time`, started through esp-rtos.
    let timg0 = esp_hal::timer::timg::TimerGroup::new(peripherals.TIMG0);
    esp_rtos::start(timg0.timer0, peripherals.FROM_CPU_INTR0);

    // Power the LCD (VCC_3V3) and the codec (CODEC_3V3); keep the pins alive.
    let _power = board::peripheral_power_on(peripherals.GPIO9);
    let _codec = board::codec_power_on(peripherals.GPIO48);
    Timer::after(Duration::from_millis(100)).await;

    // LCD: reset line, backlight, then initialise the ST77916.
    let mut reset = board::LcdReset::new(peripherals.GPIO47);
    let mut backlight = Backlight::new(peripherals.LEDC, peripherals.GPIO44);
    backlight.set(100);
    let mut lcd = match Lcd::new(
        peripherals.SPI2,
        peripherals.DMA_CH0,
        esp_vocat::lcd_pins!(peripherals),
        &mut reset,
    )
    .await
    {
        Ok(l) => l,
        Err(e) => {
            log::error!("LCD init failed: {e:?}");
            loop {}
        }
    };

    // Orientation: the ESP-IDF version of this example needed the MY mirror
    // (MADCTL bit 7) for an upright image on this panel; the crate initialises
    // with MADCTL 0x00. Confirmed upright on hardware (2026-12-29). If your
    // board shows the scene upside down, drop this line.
    if lcd.command(0x36, &[0x80]).await.is_err() {
        warn!("MADCTL write failed; orientation may be wrong");
    }

    println!("BACKLIGHT_ON");

    // Offscreen framebuffer in PSRAM.
    let mut fb = FrameBuffer::new();
    let mut ball = Ball::new();
    let mut first_frame = true;

    loop {
        ball.step();
        draw_scene(&mut fb, &ball);

        // Stream the rows that changed since the last frame over QSPI.
        if lcd.flush(&mut fb).await.is_err() {
            warn!("LCD flush failed");
        }

        if first_frame {
            println!("MOTION_DRAWN");
            first_frame = false;
        }

        Timer::after(Duration::from_millis(33)).await; // ~30 fps
    }
}

// Panic handling (message + backtrace) comes from esp-backtrace.