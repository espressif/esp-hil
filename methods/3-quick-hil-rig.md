# Level 3 — Quick HIL rig

**A bank of boards on a host, with power control and health gating.** This is
the level where HIL stops being "a board on a desk" and becomes a repeatable
regression bench. Build it with commodity parts; the whole rig can come
together in a day.

## When this level is right for you

- You need **several boards** tested (multiple chip variants, or multiple
  units of the same design).
- You need **power cycling / reset-from-host** (a board that wedges must be
  recoverable without a human pressing buttons).
- You want **unattended, repeated runs** (overnight regression, pre-merge
  checks).
- You suspect **timing, power, or radio issues** that a single desk board
  hides.

**Move up to Level 4 when:** boards live in another room or site, or a host
must reach them over TCP/IP rather than local USB.

## What you need

- **A Linux host** (a small single-board computer works well) or any Linux
  machine.
- **A powered USB hub** with enough ports for your board bank. Prefer hubs
  with **per-port power switching** so each board can be power-cycled
  independently.
- **Your board bank** (devkits or your PCBs), connected to the hub.
- **Stable device naming** so boards keep their identity across replugs.
- A test harness: **pytest-embedded** (multi-DUT capable) or your own runner.

## Flashing at this level

Every board is still on local USB, so the technology's own tool is the
straightforward path: build inside the board directory and flash it with
`idf.py flash`. A cluster flasher such as espbrew does the same job from the
same directory and needs no image paths, because it recognises the project and
reads its flash plan.

The two are nearly equal here. What separates them is Level 4, where boards
move onto the network and the technology tool no longer reaches them.

### Flashing more than one board safely

There is more than one workable answer to "which board do I mean," and they
compose. One is to give every board a stable name with `by-id` symlinks (see
below). Another is to name the port at flash time and confirm the chip behind
it. The second is the smallest change to a desk workflow, so it is the one this
example uses.

A rig holds several boards, so `idf.py flash` with no `-p` has no way to know
which board you mean. Be explicit about the port. Each board is its own
project, and its target is pinned in that project's `sdkconfig.defaults`, so
you flash each project to the port its board lives on:

```bash
idf.py -C c/esp32-c3-lcdkit -p /dev/cu.usbmodem1101 flash
idf.py -C c/esp32-s3-vocat  -p /dev/cu.usbmodem2101 flash
```

USB renumbers ports on a replug, so a port name on its own is not a stable
board identity. Before you flash, confirm which chip really sits on each port.
`esptool chip-id` connects to a port and reports the chip without writing to
flash:

```bash
esptool --port /dev/cu.usbmodem1101 chip-id
esptool --port /dev/cu.usbmodem2101 chip-id
```

Match the chip to the project target before you flash. The MAC address esptool
prints is a stable per-board identity, which helps when a rig holds two boards
of the same chip. On Linux the `by-id` symlinks from the next section give the
same stability at the device-name level.

## Setup

### 1. Physical bench

- Mount boards near the hub; label each port with the board's identity.
- Connect the hub to the host. Verify every board enumerates.
- If using per-port power switching, confirm the host can toggle each port.

### 2. Stable device naming

Use `by-id` symlinks (e.g. `/dev/serial/by-id/...`) so a board keeps a stable
name regardless of which physical USB port it lands on after a replug. Map
each identity to a logical board name in your test config.

### 3. Power control

Expose per-board power control to your test runner:

- If the hub supports per-port switching, drive it from the host (many hubs
  expose this via a simple API or sysfs).
- Otherwise, use a USB relay or a controllable PDU for coarse power cycling.

Power control is what makes a wedged board recoverable: `power off → wait →
power on → re-flash → re-test`.

### 4. Health gating (before consumer tests)

Before running real tests, prove each board is fit to test on. Flash a small
**health-check firmware** to every board and verify: it boots, its serial path
is clean, flash keeps a value, the host can reset it, and (if applicable) its
radio sees the bench network. See
[health-check-firmware.md](../howtos/health-check-firmware.md).

A board that fails health check is **quarantined**, not tested — so a red
board is never mistaken for a consumer regression.

### 5. Multi-board tests

pytest-embedded supports multi-DUT tests: parameterize the number of devices
under test and drive them together (e.g. master/slave, or two boards talking
over a bus).

```python
@pytest.mark.parametrize("count", [2], indirect=True)
def test_two_boards(dut):
    dut[0].expect("master ready")
    dut[1].expect("slave ready")
```

## Driving the rig with an agent

Everything in this chapter is a surface an AI agent can drive. ESP-IDF exposes
the same build-flash-monitor tools over MCP, so an agent can flash a board,
watch its serial output, and assert markers without a human at the keyboard.
That is a level of its own, see [Level 6: Agent-driven HIL](6-agent-driven-hil.md).

What matters here is that the bench you build is what makes an agent's runs
trustworthy. Stable device names, power control, and the health gate mean an
agent never chases a phantom failure on a board that was never fit to test.

## Common traps at this level

1. **UART handling** — still the #1 source of flakiness. Read
   [uart-handling-traps.md](../howtos/uart-handling-traps.md). In particular:
   console selection, baud, and the fact that polling a USB port can switch
   the firmware's console.
2. **Hub power limits.** A bank of boards plus Wi-Fi radio draw real current.
   Under-powering causes brownouts that look like firmware crashes. Use a
   *powered* hub and measure.
3. **Port identity drift.** Without `by-id` naming, boards swap identities on
   replug and tests target the wrong device.
4. **No health gate.** Testing boards that are themselves broken produces
   false regressions and wastes days. Always gate.
5. **Deep-sleep / low-power boards.** A board in deep sleep may not respond
   over JTAG; you may need to reset via the EN line and read results over
   UART. Design reset around this.

## What you gain

- Repeatable, unattended regression across a board bank.
- Recovery from wedged boards without human intervention.
- Trustworthy results: health-gated, stably-named, power-controlled.

## Validated example

→ [examples/3-quick-hil-rig](../examples/3-quick-hil-rig/) — a color-bar-and-
ball display demo for an ESP32-C3-LCDkit and an ESP-VoCat, held in one
directory as a board bank. Each board is a complete, self-contained project
that drives its own panel; the framebuffer format is the per-board decision.
The demo exists in five technology tracks: ESP-IDF with the raylib component
(`c/`), Rust no_std on esp-hal (`rust/`), Arduino (`arduino/`),
MicroPython (`micropython/`), and TinyGo (`tinygo/`). The ESP-IDF, Rust,
Arduino, and TinyGo tracks cover both boards; the MicroPython track covers the
C3 only for now. Flashing
is shown with `idf.py flash` and with espbrew, including the safe multi-board
workflow, and a single host script resets every connected board and asserts
the same markers. See the [example README](../examples/3-quick-hil-rig/README.md)
for the run instructions and the limitations it hits.

## Next

→ [Level 4: Network bench](4-network-bench.md) — move the bench onto the
network with an auxiliary flasher board, reachable over TCP/IP.