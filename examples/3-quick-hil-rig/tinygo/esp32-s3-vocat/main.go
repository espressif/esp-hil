// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 3 quick HIL rig - color bars + bouncing ball (ESP32-S3-VoCat,
// TinyGo).
//
// The same demo as the ESP-IDF, Rust, Arduino, and MicroPython tracks: eight
// color bars with a ball bouncing inside the round panel's inscribed circle.
// The ball is TinyGo-gopher blue #abc3d6 on this track (white on ESP-IDF/Rust,
// yellow on Arduino, cyan on MicroPython) so the running firmware is
// identifiable at a glance.
//
// Console markers (asserted by check-hardware.py):
//
//	BACKLIGHT_ON  - panel initialised, backlight on
//	MOTION_DRAWN  - first frame rendered and flushed
//
// Panel wiring (ESP32-S3-VoCat, 1.85" ST77916 360x360, a QSPI panel driven
// here over single-line SPI):
//
//	PCLK (SCK) = GPIO18   DATA0 (MOSI) = GPIO46
//	CS = GPIO14 (manual)  RST = GPIO47 (ACTIVE HIGH: high 10ms -> low 120ms)
//	BACKLIGHT = GPIO44 (high)   LCD_EN = GPIO9 (ACTIVE LOW: low powers rail)
//	DC = GPIO45 - unused: the QSPI cmd-32 framing encodes everything in the
//	command word, exactly like the ESP-IDF QSPI panel-IO driver.
//
// Why single-line SPI works on a QSPI panel: the ST77916 datasheet (section
// 8.8.5, "Quad-SPI Interface") shows the transaction INSTRUCTION byte selects
// the lane count of the data phase, while every transaction keeps the same
// [instruction][0x00][command][0x00][params/pixels] framing with CSX held low:
// 0x02 = 1-lane (SDA0 only), 0xA2 = 2-lane, 0x32 = 4-lane (quad, what the
// ESP-IDF/Arduino tracks use). The init sequence already uses 0x02 for
// commands and parameters, and the datasheet's "QSPI RGB565" table documents a
// single-lane pixel write (0x02 + RAMWR + MSB-first RGB565 on SDA0), so
// TinyGo's single-line machine.SPI drives the panel end to end - no quad mode
// and no raw register-level driver needed.
//
// SPI: machine.SPI0 (FSPI, the same peripheral the ESP-IDF track uses as
// SPI2_HOST), 40 MHz, mode 0, MSB-first. TinyGo's ESP32 SPI is full-duplex,
// so every Tx passes an rx scratch buffer to drain the RX FIFO (same pattern
// as the C3-LCDkit track).
package main

import (
	"machine"
	"math"
	"time"
)

const (
	lcdW = 360
	lcdH = 360
	// Band rendering: 15 bands of 24 rows, same as the other tracks.
	bandRows = 24

	pinPCLK = machine.GPIO18
	pinMOSI = machine.GPIO46 // DATA0
	pinCS   = machine.GPIO14
	pinRST  = machine.GPIO47 // active high
	pinBL   = machine.GPIO44
	pinEN   = machine.GPIO9 // active low

	// QSPI cmd-32 framing instruction bytes (datasheet 8.8.5).
	opCmd   = 0x02 // 1-lane command/parameter/pixel write
	opColor = 0x32 // 4-lane quad pixel write (unused here)

	// ST77916 commands.
	caset  = 0x2A
	raset  = 0x2B
	ramwr  = 0x2C
	madctl = 0x36
	colmod = 0x3A
	dispon = 0x29

	// Ball physics: same demo as the other tracks (gravity variant, like the
	// ESP-IDF raylib track: start (90,90), v=(140,-60), gravity 360 px/s^2).
	center  = 180.0 // panel centre
	rInner  = 160.0 // radius the ball centre may reach (Arduino track value)
	ballR   = 20    // ball radius (px); rim adds 2px
)

// Eight vertical bars, left to right: R G B Y C M W K (same order as the
// other tracks). Written high-byte-first for MSB-first latching.
var barColors = [8]uint16{
	0xF800, // R
	0x07E0, // G
	0x001F, // B
	0xFFE0, // Y
	0x07FF, // C
	0xF81F, // M
	0xFFFF, // W
	0x0000, // K
}

// TinyGo-gopher-blue ball (#abc3d6, this track's identity color), black rim
// for legibility on every bar.
const (
	ballColor = 0xAE1A // RGB565 of #abc3d6 (R=0xab G=0xc3 B=0xd6)
	rimColor  = 0x0000
)

var (
	spi       = machine.SPI0
	cs        = machine.Pin(pinCS)
	rst       = machine.Pin(pinRST)
	bl        = machine.Pin(pinBL)
	en        = machine.Pin(pinEN)
	band      []byte
	rxScratch []byte
)

// txCmd sends one command inside a single CS transaction using the QSPI
// cmd-32 framing: [0x02][0x00][cmd][0x00] followed by the parameter bytes.
// CSX stays low across the whole transaction (datasheet 8.8.5.1).
func txCmd(cmd byte, data []byte) {
	cs.Set(false)
	spi.Tx([]byte{opCmd, 0x00, cmd, 0x00}, rxScratch[:4])
	if len(data) > 0 {
		spi.Tx(data, rxScratch[:len(data)])
	}
	cs.Set(true)
}

// setWindow sets the CASET/RASET address window for a pixel write. Each
// takes four bytes: start_hi, start_lo, end_hi, end_lo (same as the Arduino
// track's setWindow). Getting the high bytes wrong truncates the window (e.g.
// x1=359 read as 103) and the overflowing pixels wrap, scrambling colors.
func setWindow(x0, x1, y0, y1 int) {
	txCmd(caset, []byte{byte(x0 >> 8), byte(x0), byte(x1 >> 8), byte(x1)})
	txCmd(raset, []byte{byte(y0 >> 8), byte(y0), byte(y1 >> 8), byte(y1)})
}

// panelInit runs the hardware reset, the hardware-validated init sequence
// (init_table.go, verbatim from the ESP-IDF/BSP disp_init_data), then COLMOD,
// MADCTL and DISPON — the same order as the Arduino VoCat track.
func panelInit() {
	// Hardware reset, active-high polarity (matches ESP-IDF reset_active_high=1
	// and the Arduino track): RST high 10ms -> low 120ms.
	rst.Set(true)
	time.Sleep(10 * time.Millisecond)
	rst.Set(false)
	time.Sleep(120 * time.Millisecond)

	for _, ic := range initTable {
		txCmd(ic.cmd, ic.data)
		if ic.delayMs > 0 {
			time.Sleep(time.Duration(ic.delayMs) * time.Millisecond)
		}
	}

	txCmd(colmod, []byte{0x55}) // 16 bpp RGB565
	// MADCTL: MY=0, MX=0, BGR=0. The ESP-IDF track uses mirror(false,true)
	// (=0x80, MY set) because its raylib flush path writes bands bottom-to-top;
	// this track writes bands top-to-bottom by hand, the opposite vertical
	// order, so the vertical bit must be cleared (0x00) to land right-side up.
	// Horizontal (MX/bit6) stays clear — the R G B Y C M W K bar order is
	// already correct. (User-confirmed upside-down at 0x80, 2026-12-29.)
	txCmd(madctl, []byte{0x00})
	txCmd(dispon, nil)
	time.Sleep(120 * time.Millisecond)
}

// circleSpans precomputes a filled circle's scanline spans: (dy, half-width)
// per row. The shape never changes, so the sqrt work happens once.
func circleSpans(r int) [][2]int {
	spans := make([][2]int, 0, 2*r+1)
	r2 := r * r
	for dy := -r; dy <= r; dy++ {
		dx := int(math.Sqrt(float64(r2 - dy*dy)))
		spans = append(spans, [2]int{dy, dx})
	}
	return spans
}

// drawCircleBand draws a circle into the band buffer, clipped to the band.
func drawCircleBand(y0, rows, cx, cy, r int, color uint16, spans [][2]int) {
	hi, lo := byte(color>>8), byte(color)
	for _, sp := range spans {
		yAbs := cy + sp[0]
		if yAbs < y0 || yAbs >= y0+rows {
			continue
		}
		rowOff := (yAbs - y0) * lcdW * 2
		for x := cx - sp[1]; x <= cx+sp[1]; x++ {
			if x < 0 || x >= lcdW {
				continue
			}
			band[rowOff+x*2] = hi
			band[rowOff+x*2+1] = lo
		}
	}
}

// renderBand renders one band of rows: color bars plus the ball overlay.
// Pixels are MSB-first (high byte first), matching the datasheet's single-
// lane RGB565 table (R4..B0 on SDA0).
func renderBand(y0, rows, bx, by int) {
	for y := 0; y < rows; y++ {
		rowOff := y * lcdW * 2
		for x := 0; x < lcdW; x++ {
			c := barColors[x/(lcdW/8)]
			band[rowOff+x*2] = byte(c >> 8)
			band[rowOff+x*2+1] = byte(c)
		}
	}
	// Rim first so the ball center sits on top of it.
	drawCircleBand(y0, rows, bx, by, ballR+2, rimColor, rimSpans)
	drawCircleBand(y0, rows, bx, by, ballR, ballColor, ballSpans)
}

// flushBand sets the band window and pushes the band buffer to the panel
// using the single-lane pixel write: [0x02][0x00][0x2C][0x00] + RGB565 data,
// all inside one CS transaction (datasheet 8.8.5.3 "QSPI RGB565", 0x02 table).
func flushBand(y0, rows int) {
	setWindow(0, lcdW-1, y0, y0+rows-1)
	cs.Set(false)
	spi.Tx([]byte{opCmd, 0x00, ramwr, 0x00}, rxScratch[:4])
	spi.Tx(band, rxScratch)
	cs.Set(true)
}

var (
	ballSpans [][2]int
	rimSpans  [][2]int
)

func main() {
	// Panel power rail (active low): drive EN low to power the panel.
	en.Configure(machine.PinConfig{Mode: machine.PinOutput})
	en.Set(false)

	// SPI: 40 MHz, mode 0, manual CS. SDI is unused (write-only panel).
	if err := spi.Configure(machine.SPIConfig{
		Frequency: 40 * 1000 * 1000,
		SCK:       machine.Pin(pinPCLK),
		SDO:       machine.Pin(pinMOSI),
		SDI:       machine.NoPin,
		CS:        machine.NoPin,
		Mode:      0,
	}); err != nil {
		println("SPI_ERROR:", err.Error())
		for {
			time.Sleep(time.Second)
		}
	}
	// TinyGo's ESP32 SPI runs full-duplex, so every transfer clocks garbage
	// into the RX FIFO. Passing a scratch rx buffer to every Tx drains it
	// (same pattern as the C3-LCDkit track).
	rxScratch = make([]byte, lcdW*bandRows*2)

	cs.Configure(machine.PinConfig{Mode: machine.PinOutput})
	cs.Set(true) // CS idle high
	rst.Configure(machine.PinConfig{Mode: machine.PinOutput})
	rst.Set(false)

	panelInit()

	// Backlight on, then announce the panel is alive (same order as the
	// Arduino track).
	bl.Configure(machine.PinConfig{Mode: machine.PinOutput})
	bl.Set(true)
	println("BACKLIGHT_ON")

	band = make([]byte, lcdW*bandRows*2)
	ballSpans = circleSpans(ballR)
	rimSpans = circleSpans(ballR + 2)

	// Ball state: px/s units with gravity, mirroring the ESP-IDF track's
	// physics so the "which way is down" cue is identical across tracks.
	x, y := float32(90.0), float32(90.0)
	vx, vy := float32(140.0), float32(-60.0)
	const gravity = float32(360.0) // px/s^2, same as the ESP-IDF VoCat track
	const minSpeed = float32(60.0) // px/s floor so the ball never settles
	limit := float32(rInner) - float32(ballR)
	limit2 := limit * limit

	frame := 0
	last := time.Now()
	for {
		// Frame time, clamped so a stall can't teleport the ball.
		now := time.Now()
		dt := float32(now.Sub(last).Seconds())
		last = now
		if dt > 0.1 {
			dt = 0.1
		}
		// Integrate with gravity, then reflect off the round panel's inscribed
		// circle: reflect about the outward normal and snap back onto the
		// boundary so the ball can't drift out of view.
		vy += gravity * dt
		x += vx * dt
		y += vy * dt
		dx := x - center
		dy := y - center
		d2 := dx*dx + dy*dy
		if d2 > limit2 {
			dist := float32(math.Sqrt(float64(d2)))
			nx := dx / dist
			ny := dy / dist
			dot := vx*nx + vy*ny
			vx -= 2.0 * dot * nx
			vy -= 2.0 * dot * ny
			// Snap back onto the boundary so we don't re-penetrate next frame.
			x = center + nx*limit
			y = center + ny*limit
			// Keep the bounce alive: boost back to a healthy minimum speed at
			// contact so the demo keeps moving instead of settling.
			sp2 := vx*vx + vy*vy
			if sp2 < minSpeed*minSpeed && sp2 > 1e-6 {
				s := minSpeed / float32(math.Sqrt(float64(sp2)))
				vx *= s
				vy *= s
			}
		}

		bx, by := int(x), int(y)
		for y0 := 0; y0 < lcdH; y0 += bandRows {
			rows := bandRows
			if y0+rows > lcdH {
				rows = lcdH - y0
			}
			renderBand(y0, rows, bx, by)
			flushBand(y0, rows)
		}

		frame++
		if frame == 1 {
			println("MOTION_DRAWN")
		}
		time.Sleep(33 * time.Millisecond)
	}
}