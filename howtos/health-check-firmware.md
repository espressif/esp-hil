# Howto — Health-check firmware (prove the rig before testing)

A **health check** answers one question before any consumer test runs: *is
this board, and the rig around it, fit to test on?* Gating tests behind a health
check is what turns a pile of boards into a trustworthy fleet. A board that
fails health is **quarantined**, never silently tested.

## Why gate on health

Without a health gate:

- A dead USB port, a browned-out board, or a board stuck in the bootloader
  produces a **false regression** that looks like a firmware bug.
- Engineers lose trust in the fleet and start re-running everything by hand.
- At Level 7 (regulated markets), you cannot show *why* a board passed or
  failed if there was no precondition check.

With a health gate:

- A red board is **never** a consumer's regression — the two are separated by
  design.
- Scheduling can refuse to lease an unhealthy board (Level 5).
- You get a per-board health history that doubles as maintenance evidence.

## What a health check covers

A good health check proves the *rig*, not your application. Cover at least:

| Check | Proves |
|-------|--------|
| **Boot** | The board starts and reaches a known state. |
| **Serial path** | The console is clean and readable end-to-end. |
| **Flash persistence** | A value written to flash survives a read-back (and a reset). |
| **Reset control** | The host can reset the board (EN line / power cycle). |
| **Power control** | The host can power-cycle the board (if applicable). |
| **Radio / network** | The board's radio sees the bench network (if applicable). |
| **GPIO loopback** | Digital I/O works (if the test plan uses it). |

Keep the firmware **small and dependency-light** so a health failure is never
attributed to a consumer library.

## Design rules

1. **Separate firmware.** The health-check firmware is *not* your application.
   It contains only what is needed to answer "is this rig healthy?" A red
   canary is therefore never a consumer's regression.
2. **Digest-pinned.** The rig pins a specific *release* of the health firmware
   (by digest), and the rig's own release compiles nothing. This makes one
   rig's health result comparable to another's, and reproducible years later
   (Level 7).
3. **Per-device-type definitions.** Define what "healthy" means per board
   type; a board type may opt out of a check (e.g. no radio) but should not
   silently skip one it needs.
4. **Enforced at deploy / schedule time.** Make health a precondition: a board
   that has not passed health is not leaseable / not testable.
5. **Machine-readable protocol.** Health results should be structured (JSON
   events, exit codes), not prose, so runners and agents can act on them.

## A reference protocol (newline-JSON over serial)

A compact, practical protocol for health commands. The host sends one JSON
object per line; the board replies with one JSON event per line.

**Host → board commands:**

```jsonc
{"cmd":"info"}                                  // board identity, chip, version
{"cmd":"echo","text":"..."}                     // serial path round-trip
{"cmd":"store_write","key":"k","value":"v"}     // flash/NVS persistence
{"cmd":"store_read","key":"k"}
{"cmd":"store_erase","key":"k"}
{"cmd":"wifi_scan","ssid":"only-this-one"}      // radio sees the bench network
{"cmd":"wifi_join","ssid":"x","password":"y","timeoutMs":20000}
{"cmd":"wifi_leave"}
{"cmd":"http_get","url":"http://host:port/path","timeoutMs":8000}
{"cmd":"mqtt_publish","host":"h","port":1883,"topic":"t","payload":"p"}
{"cmd":"reset"}                                 // host can reset the board
{"cmd":"gpio_mode","pin":18,"mode":"input|pullup|pulldown|output"}
{"cmd":"gpio_write","pin":18,"level":1}
{"cmd":"gpio_read","pin":18}
{"cmd":"gpio_release","pin":18}
```

**Board → host events** (one JSON object per line):

```jsonc
{"event":"boot", ...}
{"event":"info", ...}
{"event":"echo", ...}
{"event":"store", ...}
{"event":"wifi_scan", ...}
{"event":"wifi_join", ...}
{"event":"http_get", ...}
{"event":"mqtt_publish", ...}
{"event":"gpio", ...}
{"event":"resetting", ...}
{"event":"error", ...}
```

This shape is deliberately minimal: enough to prove boot, serial, flash,
reset, radio, and GPIO — the things that actually break on a bench.

## Running a health gate

A typical gate, before consumer tests:

```text
for each board in pool:
    flash health-check firmware (pinned digest)
    run health command sequence
    collect events
    if any required check fails:
        mark board UNHEALTHY -> quarantine, alert
    else:
        mark board HEALTHY -> leaseable
run consumer suites only on HEALTHY boards
```

At fleet scale (Level 5), make this a **scheduling precondition**: the
scheduler will not lease a board whose health check is stale or failing, and
persistently failing boards are **retired** from the pool.

## Common traps

1. **Health firmware that depends on consumer code.** Then a health failure
   might be your app's bug, and the gate loses its meaning. Keep it standalone.
2. **Unpinned health firmware.** If the health firmware changes with every
   rig update, health results are not comparable across rigs or time. Pin by
   digest.
3. **Skipping checks a board type needs.** Opting out is fine for genuinely
   absent hardware (no radio), but a missing serial/flash/reset check hides
   real faults.
4. **Health as a one-off.** Health must be re-checked when a board is
   reconnected, power-cycled, or after a fleet change — not just once at
   bring-up.
5. **Prose-only results.** If health output is human text, automation can't
   gate on it. Emit structure.

## See also

- [Level 3: Quick HIL rig](../methods/3-quick-hil-rig.md) — health gating on a
  small bench.
- [Level 5: Fleet CI](../methods/5-fleet-ci.md) — health as a scheduling
  precondition.
- [Level 7: Long-term product support](../methods/7-long-term-product-support.md)
  — pinned, reproducible health evidence across the support period.