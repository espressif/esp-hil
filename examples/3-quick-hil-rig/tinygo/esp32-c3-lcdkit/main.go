// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

// ESP-HIL Level 3 quick HIL rig - color bars + bouncing ball (ESP32-C3-LCDkit,
// TinyGo).
//
// The same demo as the ESP-IDF, Rust, Arduino, and MicroPython tracks: eight
// color bars with a ball bouncing inside the round panel's inscribed circle,
// ~30 fps. The ball is TinyGo-gopher blue #abc3d6 on this track (white on
// ESP-IDF/Rust, yellow on Arduino, cyan on MicroPython) so the running
// firmware is identifiable at a glance.
//
// Console markers (asserted by check-hardware.py):
//
//	BACKLIGHT_ON  - panel initialised, backlight on
//	MOTION_DRAWN  - first frame rendered and flushed
//
// Panel wiring (ESP32-C3-LCDkit, 1.28" GC9A01 240x240, standard SPI):
//
//	MOSI=0  SCK=1  DC=2  CS=7  RST=NC  BL=5
//
// machine.SPI2 on the ESP32-C3 is the general-purpose SPI host — the same
// peripheral the ESP-IDF track uses. TinyGo's machine.SPI chunks transfers
// at 64 bytes and would toggle a hardware CS per chunk, so CS is left to a
// manual GPIO here: each panel command is wrapped in one CS transaction.
//
// Pixels are written high-byte-first into the band buffer, which is the byte
// order the GC9A01 latches over SPI — no swap step needed.
package main

import (
	"encoding/hex"
	"math"
	"time"

	"machine"
)

const (
	// Board wiring.
	pinMOSI = machine.GPIO0
	pinSCK  = machine.GPIO1
	pinDC   = machine.GPIO2
	pinCS   = machine.GPIO7
	pinBL   = machine.GPIO5

	lcdW = 240
	lcdH = 240

	// GC9A01 commands.
	swreset = 0x01
	caset   = 0x2A
	raset   = 0x2B
	ramwr   = 0x2C
	madctl  = 0x36
	colmod  = 0x3A
	slput   = 0x11
	invon   = 0x21
	dispon  = 0x29

	// Ball physics: circular boundary, same demo as the other tracks.
	center = 120.0 // panel centre
	rInner = 106.0 // radius the ball centre may reach
	ballR  = 10    // ball radius (px); rim adds 2px

	// Band rendering: a full frame (115200 bytes) would fit this chip's RAM,
	// but bands keep the working set small and match the other tracks.
	bandRows = 24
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

// Panel init sequence, mirroring the hardware-validated ESP-IDF track:
// SWRESET, SLPOUT, COLMOD 0x55 (16 bpp), the vendor-specific table from the
// esp_lcd_gc9a01 component, INVON, DISPON, then MADCTL 0x48 LAST (this kit's
// MADCTL axes are swapped vs. the usual convention; see panelInit).
type initCmd struct {
	cmd   byte
	data  string // hex-encoded payload
	delay time.Duration
}

var initCmds = []initCmd{
	{0xFE, "", 0},
	{0xEF, "", 0},
	{0xEB, "14", time.Millisecond},
	{0x84, "60", time.Millisecond},
	{0x85, "FF", time.Millisecond},
	{0x86, "FF", time.Millisecond},
	{0x87, "FF", time.Millisecond},
	{0x8E, "FF", time.Millisecond},
	{0x8F, "FF", time.Millisecond},
	{0x88, "0A", time.Millisecond},
	{0x89, "23", time.Millisecond},
	{0x8A, "00", time.Millisecond},
	{0x8B, "80", time.Millisecond},
	{0x8C, "01", time.Millisecond},
	{0x8D, "03", time.Millisecond},
	{0x90, "08080808", 4 * time.Millisecond},
	{0xFF, "600104", 3 * time.Millisecond},
	{0xC3, "13", time.Millisecond},
	{0xC4, "13", time.Millisecond},
	{0xC9, "30", time.Millisecond},
	{0xBE, "11", time.Millisecond},
	{0xE1, "100E", 2 * time.Millisecond},
	{0xDF, "210C02", 3 * time.Millisecond},
	{0xF0, "45090808262A", 6 * time.Millisecond},
	{0xF1, "43707236376F", 6 * time.Millisecond},
	{0xF2, "45090808262A", 6 * time.Millisecond},
	{0xF3, "43707236376F", 6 * time.Millisecond},
	{0xED, "1B0B", 2 * time.Millisecond},
	{0xAE, "77", time.Millisecond},
	{0xCD, "63", time.Millisecond},
	{0x70, "0707040E0F09070803", 9 * time.Millisecond},
	{0xE8, "34", time.Millisecond},
	{0x60, "380B6D6D39F06D6D", 8 * time.Millisecond},
	{0x61, "38F46D6D38F76D6D", 8 * time.Millisecond},
	{0x62, "380D71ED7070380F71EF7070", 12 * time.Millisecond},
	{0x63, "381171F17070381371F37070", 12 * time.Millisecond},
	{0x64, "2829F101F10007", 7 * time.Millisecond},
	{0x66, "3C00CD67454510000000", 10 * time.Millisecond},
	{0x67, "003C0000000154103298", 10 * time.Millisecond},
	{0x74, "10458000004E00", 7 * time.Millisecond},
	{0x98, "3E07", 2 * time.Millisecond},
	{0x99, "3E07", 2 * time.Millisecond},
}

var (
	spi       = machine.SPI2
	dc        = machine.Pin(pinDC)
	cs        = machine.Pin(pinCS)
	bl        = machine.Pin(pinBL)
	band      []byte
	rxScratch []byte
)

func hexb(s string) []byte {
	b, _ := hex.DecodeString(s)
	return b
}

// cmd sends one panel command, optionally with data bytes, inside a single
// manual-CS transaction: CS stays low across the command byte and its data
// (only DC toggles), mirroring the ESP-IDF panel-IO driver, which keeps CS
// asserted over command+param (SPI_TRANS_CS_KEEP_ACTIVE). The GC9A01 latches
// command and parameters as one continuous frame, so CS must not rise between
// them. DC and CS are configured in main().
func cmd(opcode byte, data []byte) {
	dc.Set(false)
	cs.Set(false)
	spi.Tx([]byte{opcode}, rxScratch[:1])
	if len(data) > 0 {
		dc.Set(true)
		spi.Tx(data, rxScratch[:len(data)])
	}
	cs.Set(true)
}

func panelInit() {
	// RST is unconnected on this kit, so start from a defined state with a
	// software reset, as the ESP-IDF gc9a01 driver does when reset_gpio_num<0.
	cmd(swreset, nil)
	time.Sleep(120 * time.Millisecond)
	cmd(slput, nil)
	time.Sleep(100 * time.Millisecond)
	cmd(colmod, []byte{0x55}) // 16 bpp
	for _, ic := range initCmds {
		cmd(ic.cmd, hexb(ic.data))
		if ic.delay > 0 {
			time.Sleep(ic.delay)
		}
	}
	cmd(invon, nil)
	cmd(dispon, nil)
	// MADCTL goes LAST, after the vendor table. Empirically this kit's panel
	// behaves with the MADCTL axes swapped vs. the usual convention: the MY bit
	// (bit 6) drives the horizontal mirror and the MX bit (bit 7) drives the
	// vertical. Measured: 0xC8 -> K bar on the right but upside down; 0x88 ->
	// K bar on the left and upside down. So right-side-up + K-right is MY set,
	// MX clear: 0x48 (MX=0, MY=1, BGR=1).
	cmd(madctl, []byte{0x48})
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

// flushBand sets the band window and pushes the band buffer to the panel.
func flushBand(y0, rows int) {
	yEnd := y0 + rows - 1
	cmd(caset, []byte{0, 0, 0, byte(lcdW - 1)})
	// RASET takes exactly four bytes: y_start_hi, y_start_lo, y_end_hi, y_end_lo.
	cmd(raset, []byte{byte(y0 >> 8), byte(y0), byte(yEnd >> 8), byte(yEnd)})
	// RAMWR is a COMMAND: its opcode byte must be clocked with DC low, exactly
	// as ESP-IDF's panel-IO driver does, and only the pixel data that follows
	// goes out with DC high. Driving DC high for the opcode makes the panel
	// treat 0x2C as a data byte, so it never enters RAM-write mode, GRAM is
	// never written, and the screen stays blank. (cmd() leaves DC high after
	// RASET's parameters, so pull it low again here.)
	dc.Set(false)                        // DC low: RAMWR opcode is a command
	cs.Set(false)
	spi.Tx([]byte{ramwr}, rxScratch[:1]) // DC low: RAMWR opcode
	dc.Set(true)                         // DC high: pixel data
	spi.Tx(band, rxScratch)
	cs.Set(true)
}

var (
	ballSpans [][2]int
	rimSpans  [][2]int
)

func main() {
	// SPI: 40 MHz, mode 0, manual CS/DC. SDI is unused (write-only panel).
	if err := spi.Configure(machine.SPIConfig{
		Frequency: 40 * 1000 * 1000,
		SCK:       machine.Pin(pinSCK),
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
	// machine.SPI hardwires the C3 GPSPI into full-duplex (USER.DOUTDIN=1,
	// USR_MISO=1). ESP-IDF — the proven driver for this panel — instead runs
	// every write-only transaction in half-duplex (DOUTDIN=0, USR_MISO=0), so
	// the unconnected MISO line never feeds the RX FIFO. Match ESP-IDF by
	// clearing those USER bits after Configure (which is what sets them).
	spi.Bus.SetUSER_USR_MISO(0)
	spi.Bus.SetUSER_DOUTDIN(0)
	dc.Configure(machine.PinConfig{Mode: machine.PinOutput})
	cs.Configure(machine.PinConfig{Mode: machine.PinOutput})
	cs.Set(true) // CS idle high

	// The C3's GPSPI runs full-duplex, so every transfer pushes the bytes it
	// clocks in (MISO is unconnected: garbage) into the RX FIFO. TinyGo's Tx
	// only drains that FIFO when handed an rx buffer; with a nil buffer the
	// FIFO overflows and the panel stops receiving. ESP-IDF sidesteps this by
	// switching the peripheral to half-duplex for write-only transactions,
	// which machine.SPI does not expose. Passing a scratch rx buffer drains
	// the FIFO after every transfer instead.
	rxScratch = make([]byte, lcdW*bandRows*2)

	panelInit()
	bl.Configure(machine.PinConfig{Mode: machine.PinOutput})
	bl.Set(true)
	println("BACKLIGHT_ON")

	band = make([]byte, lcdW*bandRows*2)
	ballSpans = circleSpans(ballR)
	rimSpans = circleSpans(ballR + 2)

	// Ball state: px/s units with gravity, mirroring the ESP-IDF track's
	// physics so the "which way is down" cue is identical across tracks.
	x, y := float32(60.0), float32(60.0)
	vx, vy := float32(95.0), float32(-40.0)
	const gravity = float32(240.0) // px/s^2, same as the ESP-IDF track
	const minSpeed = float32(60.0) // px/s floor so the ball never settles
	limit := float32(rInner) - float32(ballR)
	limit2 := limit * limit

	frame := 0
	last := time.Now()
	for {
		// Frame time, clamped like ESP-IDF so a stall can't teleport the ball.
		now := time.Now()
		dt := float32(now.Sub(last).Seconds())
		last = now
		if dt > 0.1 {
			dt = 0.1
		}
		// Integrate with gravity, then reflect off the round panel's inscribed
		// circle exactly like the ESP-IDF track: reflect about the outward normal
		// and snap back onto the boundary so the ball can't drift out of view.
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
			// Keep the bounce alive: if the ball reached the boundary too slowly
			// to bounce visibly (gravity + discrete steps can sap the speed),
			// boost it back up to a healthy minimum so the demo keeps moving
			// instead of settling at the bottom of the circle.
			sp2 := vx*vx + vy*vy
			if sp2 < minSpeed*minSpeed && sp2 > 1e-6 {
				s := minSpeed / float32(math.Sqrt(float64(sp2)))
				vx *= s
				vy *= s
			}
		}

		bx, by := int(x), int(y)
		for y0 := 0; y0 < lcdH; y0 += bandRows {
			renderBand(y0, bandRows, bx, by)
			flushBand(y0, bandRows)
		}

		frame++
		if frame == 1 {
			println("MOTION_DRAWN")
		}
		time.Sleep(33 * time.Millisecond)
	}
}