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

## Next

→ [Level 4: Network bench](4-network-bench.md) — move the bench onto the
network with an auxiliary flasher board, reachable over TCP/IP.