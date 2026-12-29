# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0

# ESP-HIL Level 3 quick HIL rig - color bars + bouncing ball (ESP32-C3-LCDkit,
# MicroPython).
#
# The same demo as the ESP-IDF, Rust, and Arduino tracks: eight color bars
# with a ball bouncing inside the round panel's inscribed circle, ~30 fps.
# The ball is CYAN on this track (white on ESP-IDF/Rust, yellow on Arduino)
# so the running firmware is identifiable at a glance.
#
# Console markers (asserted by check-hardware.py): one marker when the
# backlight comes on, one when the first frame is flushed. Both are printed
# via runtime concatenation (see the print statements below) so that
# delivering this script through the REPL in paste mode cannot false-positive
# the host-side check: the paste-mode echo of the source must never contain
# the marker strings themselves. Do not write the marker literals in this
# file, comments included.
#
# Panel wiring (ESP32-C3-LCDkit, 1.28" GC9A01 240x240, standard SPI):
#   MOSI=0  SCK=1  DC=2  CS=7  RST=NC  BL=5
# machine.SPI(1) on the ESP32-C3 is the SPI2 host, the same general-purpose
# peripheral the ESP-IDF track uses.
#
# Pixel byte order: framebuf stores RGB565 pixels little-endian (low byte
# first, verified empirically), but the GC9A01 latches pixels MSB-first over
# SPI. The color constants below are therefore pre-swapped: passing them to
# framebuf puts the high byte of each pixel at the lower buffer address, so
# the buffer bytes go out on the wire in the order the panel expects. This
# avoids a per-pixel swap loop every frame.

import time
import math

import framebuf
from machine import Pin, SPI

# --- Board wiring ---
PIN_MOSI = 0
PIN_SCK = 1
PIN_DC = 2
PIN_CS = 7
PIN_BL = 5

LCD_W = 240
LCD_H = 240

# --- GC9A01 commands ---
CASET = 0x2A
RASET = 0x2B
RAMWR = 0x2C
MADCTL = 0x36
COLMOD = 0x3A
SLPOUT = 0x11
INVON = 0x21
DISPON = 0x29

# --- Panel init sequence ---
# Mirrors the hardware-validated ESP-IDF track: SLPOUT, MADCTL 0xC8 (MX+MY+
# BGR), COLMOD 0x55 (16 bpp), the vendor-specific init table from the
# esp_lcd_gc9a01 component (vendor_specific_init_default), INVON, DISPON.
# Each table entry: (command, data bytes, delay ms after the command).
INIT_CMDS = [
    (0xFE, bytes.fromhex("00"), 0),
    (0xEF, bytes.fromhex("00"), 0),
    (0xEB, bytes.fromhex("14"), 1),
    (0x84, bytes.fromhex("60"), 1),
    (0x85, bytes.fromhex("FF"), 1),
    (0x86, bytes.fromhex("FF"), 1),
    (0x87, bytes.fromhex("FF"), 1),
    (0x8E, bytes.fromhex("FF"), 1),
    (0x8F, bytes.fromhex("FF"), 1),
    (0x88, bytes.fromhex("0A"), 1),
    (0x89, bytes.fromhex("23"), 1),
    (0x8A, bytes.fromhex("00"), 1),
    (0x8B, bytes.fromhex("80"), 1),
    (0x8C, bytes.fromhex("01"), 1),
    (0x8D, bytes.fromhex("03"), 1),
    (0x90, bytes.fromhex("08080808"), 4),
    (0xFF, bytes.fromhex("600104"), 3),
    (0xC3, bytes.fromhex("13"), 1),
    (0xC4, bytes.fromhex("13"), 1),
    (0xC9, bytes.fromhex("30"), 1),
    (0xBE, bytes.fromhex("11"), 1),
    (0xE1, bytes.fromhex("100E"), 2),
    (0xDF, bytes.fromhex("210C02"), 3),
    (0xF0, bytes.fromhex("45090808262A"), 6),
    (0xF1, bytes.fromhex("43707236376F"), 6),
    (0xF2, bytes.fromhex("45090808262A"), 6),
    (0xF3, bytes.fromhex("43707236376F"), 6),
    (0xED, bytes.fromhex("1B0B"), 2),
    (0xAE, bytes.fromhex("77"), 1),
    (0xCD, bytes.fromhex("63"), 1),
    (0x70, bytes.fromhex("0707040E0F09070803"), 9),
    (0xE8, bytes.fromhex("34"), 1),
    (0x60, bytes.fromhex("380B6D6D39F06D6D"), 8),
    (0x61, bytes.fromhex("38F46D6D38F76D6D"), 8),
    (0x62, bytes.fromhex("380D71ED7070380F71EF7070"), 12),
    (0x63, bytes.fromhex("381171F17070381371F37070"), 12),
    (0x64, bytes.fromhex("2829F101F10007"), 7),
    (0x66, bytes.fromhex("3C00CD67454510000000"), 10),
    (0x67, bytes.fromhex("003C0000000154103298"), 10),
    (0x74, bytes.fromhex("10458000004E00"), 7),
    (0x98, bytes.fromhex("3E07"), 2),
    (0x99, bytes.fromhex("3E07"), 2),
]

# --- Colors, pre-swapped for MSB-first latching (see header note) ---
# Eight vertical bars, left to right: R G B Y C M W K (same order as the
# other tracks).
BAR_COLORS = [
    0x00F8,  # R (0xF800 swapped)
    0xE007,  # G (0x07E0 swapped)
    0x1F00,  # B (0x001F swapped)
    0xE0FF,  # Y (0xFFE0 swapped)
    0xFF07,  # C (0x07FF swapped)
    0x1FF8,  # M (0xF81F swapped)
    0xFFFF,  # W (0xFFFF swapped)
    0x0000,  # K (0x0000 swapped)
]
# Cyan ball (this track's identity color), black rim for legibility on
# every bar.
BALL_COLOR = 0xFF07  # 0x07FF swapped
RIM_COLOR = 0x0000

# --- Ball physics: circular boundary, same demo as the other tracks ---
CENTER = 120.0  # panel centre
R_INNER = 106.0  # radius the ball centre may reach
BALL_R = 10  # ball radius (px); rim adds 2px

spi = SPI(1, baudrate=40_000_000, polarity=0, phase=0,
          sck=Pin(PIN_SCK), mosi=Pin(PIN_MOSI))
dc = Pin(PIN_DC, Pin.OUT)
cs = Pin(PIN_CS, Pin.OUT)
bl = Pin(PIN_BL, Pin.OUT)
cs.value(1)  # CS idle high


def cmd(opcode, data=b""):
    """Send one panel command, optionally with data bytes."""
    dc.value(0)
    cs.value(0)
    spi.write(bytes([opcode]))
    cs.value(1)
    if data:
        dc.value(1)
        cs.value(0)
        spi.write(data)
        cs.value(1)


def panel_init():
    cmd(SLPOUT)
    time.sleep_ms(100)
    cmd(MADCTL, bytes([0xC8]))  # MX+MY+BGR, as the ESP-IDF track
    cmd(COLMOD, bytes([0x55]))  # 16 bpp
    for opcode, data, delay in INIT_CMDS:
        cmd(opcode, data)
        if delay:
            time.sleep_ms(delay)
    cmd(INVON)
    cmd(DISPON)
    time.sleep_ms(120)


def circle_spans(r):
    """Precompute a filled circle's scanline spans: (dy, half-width) per row.
    The shape never changes, so the sqrt work happens once, not per frame."""
    spans = []
    r2 = r * r
    for dy in range(-r, r + 1):
        dx = int(math.sqrt(r2 - dy * dy))
        spans.append((dy, dx))
    return spans


def draw_circle_band(fb, cx, cy, y0, rows, spans, color):
    """Draw a circle into a band frame buffer, clipped to the band rows."""
    for dy, dx in spans:
        y_abs = cy + dy
        if y0 <= y_abs < y0 + rows:
            fb.hline(cx - dx, y_abs - y0, 2 * dx + 1, color)


def render_band(fb, y0, rows, bx, by, bar_w):
    """Render one band of rows: color bars plus the ball overlay."""
    for i in range(8):
        fb.fill_rect(i * bar_w, 0, bar_w, rows, BAR_COLORS[i])
    # Rim first so the ball center sits on top of it.
    draw_circle_band(fb, bx, by, y0, rows, RIM_SPANS, RIM_COLOR)
    draw_circle_band(fb, bx, by, y0, rows, BALL_SPANS, BALL_COLOR)


def flush_band(y0, rows):
    """Set the band window and push the band buffer to the panel."""
    y_end = y0 + rows - 1
    cmd(CASET, bytes([0, 0, 0, LCD_W - 1]))
    # RASET takes exactly four bytes: y_start_hi, y_start_lo, y_end_hi, y_end_lo.
    cmd(RASET, bytes([y0 >> 8, y0 & 0xFF, y_end >> 8, y_end & 0xFF]))
    dc.value(1)
    cs.value(0)
    spi.write(bytes([RAMWR]))
    spi.write(band)
    cs.value(1)


panel_init()
bl.value(1)
print("BACKLIGHT_" + "ON")

# Band buffer instead of a full frame: 240 * 240 * 2 = 115200 bytes does not
# fit the MicroPython heap on this chip, so render and flush 24 rows at a
# time (the same band approach the ESP-IDF and VoCat tracks use).
BAND_ROWS = 24
band = bytearray(LCD_W * BAND_ROWS * 2)
fb = framebuf.FrameBuffer(band, LCD_W, BAND_ROWS, framebuf.RGB565)

BALL_SPANS = circle_spans(BALL_R)
RIM_SPANS = circle_spans(BALL_R + 2)

bar_w = LCD_W // 8
x, y = 80.0, 80.0
vx, vy = 1.6, 1.1
limit = R_INNER - BALL_R

frame = 0
while True:
    # Integrate, then reflect off the circular boundary. v' = v - 2(v.d)d/|d|^2
    # needs no sqrt. Reflect only when outside the boundary and moving further
    # out.
    x += vx
    y += vy
    dx = x - CENTER
    dy = y - CENTER
    d2 = dx * dx + dy * dy
    if d2 > limit * limit:
        dot = vx * dx + vy * dy
        if dot > 0:
            vx -= 2.0 * dot * dx / d2
            vy -= 2.0 * dot * dy / d2

    bx, by = int(x), int(y)
    for y0 in range(0, LCD_H, BAND_ROWS):
        render_band(fb, y0, BAND_ROWS, bx, by, bar_w)
        flush_band(y0, BAND_ROWS)

    frame += 1
    if frame == 1:
        print("MOTION_" + "DRAWN")
    time.sleep_ms(33)