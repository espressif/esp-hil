// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

//! Level 3 HIL rig example — Rust no_std variant, ESP32-C3-LCDkit.
//!
//! Same demo as the ESP-IDF version of this example: eight color bars with
//! a ball bouncing inside the round 240x240 GC9A01 panel. The scene is
//! drawn into an offscreen framebuffer (heap, internal RAM) and flushed to
//! the panel in one SPI transfer per frame.
//!
//! Console markers, asserted by `check-hardware.py`:
//!   BACKLIGHT_ON  — panel initialised, backlight on
//!   MOTION_DRAWN  — first frame reached the panel

#![no_std]
#![no_main]

extern crate alloc;

// ESP-IDF app descriptor required by newer espflash.
esp_bootloader_esp_idf::esp_app_desc!();

use alloc::boxed::Box;

use embedded_graphics::{
    pixelcolor::Rgb565,
    prelude::*,
    primitives::{Circle, PrimitiveStyle, Rectangle},
};
use embedded_graphics_framebuf::{FrameBuf, backends::FrameBufferBackend};
use embedded_hal::delay::DelayNs;
use embedded_hal_bus::spi::ExclusiveDevice;
// Links esp-backtrace's panic handler (message + backtrace) into the binary.
use esp_backtrace as _;
use esp_hal::{
    Blocking,
    dma::{DmaRxBuf, DmaTxBuf},
    delay::Delay,
    dma_buffers,
    gpio::{Level, Output, OutputConfig},
    main,
    spi::master::{Spi, SpiDmaBus},
    time::Rate,
};
use esp_println::println;
use mipidsi::{
    Builder,
    interface::SpiInterface,
    models::GC9A01,
    options::{ColorInversion, ColorOrder, Orientation},
};

// --- Panel geometry ---
const LCD_W: usize = 240;
const LCD_H: usize = 240;

// --- Ball physics: circular boundary, same demo as the ESP-IDF example ---
const CENTER: f32 = 120.0; // panel centre
const R_INNER: f32 = 106.0; // radius the ball centre may reach
const BALL_R: u32 = 10;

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

/// A boxed pixel array implementing `FrameBufferBackend`, so the framebuffer
/// lives on the heap (the C3's internal RAM is tight).
struct HeapBuffer<C: PixelColor, const N: usize>(Box<[C; N]>);

impl<C: PixelColor, const N: usize> HeapBuffer<C, N> {
    fn new(data: Box<[C; N]>) -> Self {
        Self(data)
    }
}

impl<C: PixelColor, const N: usize> core::ops::Deref for HeapBuffer<C, N> {
    type Target = [C; N];
    fn deref(&self) -> &Self::Target {
        &self.0
    }
}

impl<C: PixelColor, const N: usize> core::ops::DerefMut for HeapBuffer<C, N> {
    fn deref_mut(&mut self) -> &mut Self::Target {
        &mut self.0
    }
}

impl<C: PixelColor, const N: usize> FrameBufferBackend for HeapBuffer<C, N> {
    type Color = C;
    fn set(&mut self, index: usize, color: Self::Color) {
        self.0[index] = color;
    }
    fn get(&self, index: usize) -> Self::Color {
        self.0[index]
    }
    fn nr_elements(&self) -> usize {
        N
    }
}

// --- Concrete display type: GC9A01 over a DMA SPI bus ---
type LcdDisplay = mipidsi::Display<
    SpiInterface<
        'static,
        ExclusiveDevice<SpiDmaBus<'static, Blocking>, Output<'static>, Delay>,
        Output<'static>,
    >,
    GC9A01,
    Output<'static>,
>;

type FbBuffer = HeapBuffer<Rgb565, { LCD_W * LCD_H }>;
type Screen = FrameBuf<Rgb565, FbBuffer>;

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
            x: 80.0,
            y: 80.0,
            vx: 1.6,
            vy: 1.1,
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
fn draw_scene(fb: &mut Screen, ball: &Ball) {
    fb.clear(Rgb565::BLACK).unwrap();

    let bar_w = (LCD_W as i32) / 8;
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

#[main]
fn main() -> ! {
    let peripherals = esp_hal::init(esp_hal::Config::default());
    // Heap for the framebuffer: 240*240*2 = 115200 bytes plus slack.
    esp_alloc::heap_allocator!(size: 150_000);
    esp_println::logger::init_logger_from_env();

    // --- SPI + DMA for the panel (LCDkit pins) ---
    #[allow(clippy::manual_div_ceil)]
    let (rx_buffer, rx_descriptors, tx_buffer, tx_descriptors) = dma_buffers!(1024);
    let dma_rx_buf = DmaRxBuf::new(rx_descriptors, rx_buffer).unwrap();
    let dma_tx_buf = DmaTxBuf::new(tx_descriptors, tx_buffer).unwrap();

    let spi = Spi::<Blocking>::new(
        peripherals.SPI2,
        esp_hal::spi::master::Config::default()
            .with_frequency(Rate::from_mhz(40))
            .with_mode(esp_hal::spi::Mode::_0),
    )
    .unwrap()
    .with_sck(peripherals.GPIO1)
    .with_mosi(peripherals.GPIO0)
    .with_dma(peripherals.DMA_CH0)
    .with_buffers(dma_rx_buf, dma_tx_buf);
    let cs = Output::new(peripherals.GPIO7, Level::High, OutputConfig::default());
    let spi_device = ExclusiveDevice::new(spi, cs, Delay::new()).unwrap();

    let lcd_dc = Output::new(peripherals.GPIO2, Level::Low, OutputConfig::default());
    // Leak a buffer to get a 'static mutable command buffer for the interface.
    let buffer: &'static mut [u8; 512] = Box::leak(Box::new([0u8; 512]));
    let di = SpiInterface::new(spi_device, lcd_dc, buffer);

    let mut display_delay = Delay::new();
    display_delay.delay_ns(500_000);

    // LCDkit reset line.
    let reset = Output::new(peripherals.GPIO10, Level::Low, OutputConfig::default());

    // GC9A01: BGR order + inversion, and the MX+MY mirror this panel needs
    // (verified on hardware with the ESP-IDF version of this example).
    let mut display: LcdDisplay = Builder::new(GC9A01, di)
        .reset_pin(reset)
        .display_size(LCD_W as u16, LCD_H as u16)
        .color_order(ColorOrder::Bgr)
        .invert_colors(ColorInversion::Inverted)
        .orientation(Orientation::new().flip_horizontal().flip_vertical())
        .init(&mut display_delay)
        .unwrap();

    display.clear(Rgb565::BLACK).unwrap();

    // Backlight.
    let mut backlight = Output::new(peripherals.GPIO5, Level::Low, OutputConfig::default());
    backlight.set_high();
    println!("BACKLIGHT_ON");

    // Offscreen framebuffer.
    let fb_data: Box<[Rgb565; LCD_W * LCD_H]> = Box::new([Rgb565::BLACK; LCD_W * LCD_H]);
    let mut fb = Screen::new(HeapBuffer::new(fb_data), LCD_W, LCD_H);

    let mut ball = Ball::new();
    let mut frame_delay = Delay::new();
    let mut first_frame = true;

    loop {
        ball.step();
        draw_scene(&mut fb, &ball);

        // One SPI transfer for the whole frame.
        display
            .fill_contiguous(
                &Rectangle::new(Point::zero(), fb.size()),
                fb.data.iter().copied(),
            )
            .unwrap();

        if first_frame {
            println!("MOTION_DRAWN");
            first_frame = false;
        }

        frame_delay.delay_ms(33); // ~30 fps
    }
}

// Panic handling (message + backtrace) comes from esp-backtrace.