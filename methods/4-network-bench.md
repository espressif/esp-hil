# Level 4 — Network bench

**Boards on the network, driven over TCP/IP by an auxiliary flasher board.**
Once distance, scale, or shared access enters the picture, put a small
network-attached flasher next to the boards and let a central host flash,
monitor, and power-cycle them over the network.

## When this level is right for you

- Boards live in **another room, lab, or site** — a human cannot sit next to
  them.
- Multiple people or machines must **share** the same physical bench.
- You want the bench to be **headless and remotely operable** (flash, monitor,
  reset, power-cycle over the network).
- You are moving from "a rig on one host" toward "a fleet" (Level 5).

**Move up to Level 5 when:** you need scheduled runs across many benches,
leasing/mutual-exclusion, and retained CI evidence.

## The pattern: auxiliary flasher node

The recommended shape (exemplified by **espbrew-node**, an ESP32-based
network-attached USB flasher):

```
┌─────────────────────────────────────────────────────────┐
│  Central host (CI / developer machine)                  │
│    - test runner / job queue                            │
│    - speaks the bench API over Ethernet/Wi-Fi           │
└───────────────┬─────────────────────────────────────────┘
                │  TCP/IP — HTTP/HTTPS (Ethernet or Wi-Fi)
    ┌───────────┼───────────┬─────────────────┐
    ▼           ▼           ▼                 ▼
┌────────┐ ┌────────┐ ┌────────┐        ┌────────┐
│ node 1 │ │ node 2 │ │ node 3 │  ...   │ node N │   ← auxiliary flasher boards
│ (ESP32 │ │ (ESP32 │ │ (ESP32 │        │ (ESP32 │      (network-attached USB hosts)
│  + USB │ │  + USB │ │  + USB │        │  + USB │
│  host) │ │  host) │ │  host) │        │  host) │
└───┬────┘ └───┬────┘ └───┬────┘        └───┬────┘
    │ USB      │ USB      │ USB             │ USB
    ▼          ▼          ▼                 ▼
┌────────┐ ┌────────┐ ┌────────┐        ┌────────┐
│ target │ │ target │ │ target │  ...   │ target │   ← the boards under test
│ board  │ │ board  │ │ board  │        │ board  │
└────────┘ └────────┘ └────────┘        └────────┘
```

Each **node** is a small ESP32 board with a USB host port. It:

- Flashes, monitors, and restarts any **target board** plugged into its USB
  port.
- Serves a cluster API over TCP/IP (HTTP/HTTPS, with WebSocket for live
  streams) so the central host can drive it remotely.
- Can **self-update** over the same API (OTA).
- Optionally exposes **power control** (USB-hub port switching) and **camera
  capture** for visual verification.

Naming convention used by espbrew: *node* = the network-attached flasher;
*target* = the board under test plugged into the node.

## Setup

### 1. Choose node hardware

Any ESP32 board with USB host (OTG) capability and Ethernet or Wi-Fi works.
Reference designs exist for boards with RGMII/RMII Ethernet and for PoE
variants. Each node needs:

- Ethernet (or reliable Wi-Fi) for the cluster API.
- A USB host port for the target board.
- Optionally: per-port USB power switching, a camera, status LED.

The [espbrew-node](https://github.com/georgik/espbrew-node) firmware ships
board projects for several node designs; these are the ones validated on a
bench:

| Node board | Network | Notes |
|---|---|---|
| ESP32-S31 Korvo-1 | Wi-Fi | Camera support; no Ethernet |
| ESP32-P4 Function EV board | Ethernet (RMII) | The board's ESP32-C6 (ESP32-C5 on the P4X variant) adds Wi-Fi for the board's own use; the node firmware serves the cluster API over the P4's Ethernet |
| M5Stack Unit PoE-P4 | PoE + Ethernet (RMII) | Power over Ethernet; no auxiliary radio |

The ESP32-P4 chip has no Wi-Fi radio of its own. The Function EV board pairs
it with an ESP32-C6 (the P4X variant with an ESP32-C5), so the board can do
wireless — but the node firmware reaches the cluster API over the P4's
Ethernet. The Unit PoE-P4 has no auxiliary radio: it is Ethernet/PoE only.
When power and data cabling matter, the PoE variant removes the separate
supply wire at the cost of a PoE-capable switch or a PoE injector.

### 2. Stand up the cluster

Run a **leader** node (or a small server) that presents the bench API and job
queue; **peer** nodes register with it (often via mDNS) and report the targets
attached to their USB ports. The central host talks only to the leader.

Key properties to preserve:

- **Serial port locking** — two jobs must never grab the same target.
- **Busy-port tolerance** — a flash should retry through the brief window when
  a boot-log probe or USB re-enumeration holds the port.
- **Explicit device identity** — map each target to a logical id (chip, alias,
  description) in config rather than relying on auto-probing, so a board is
  never probed mid-job.

### 3. Flashing over the network

The node abstracts the flashing protocol; the central host issues a flash job
and the node performs it over USB to the target. See
[flashing-protocols.md](../howtos/flashing-protocols.md) for the protocols
involved (UART/esptool over the node's USB, and network options such as
`socket://` and OTA).

### 4. Monitoring and verification over the network

- Stream target serial output to the central host (WebSocket), with
  exit-on-pattern and boot-log capture.
- For display/UI verification, a node-side camera can capture a frame and
  extract it (e.g. via a framebuffer screenshot protocol) so a "snap" returns
  just the board image.

## A validated workflow with espbrew

`espbrew` (client) and `espbrew-node` (firmware) implement this pattern end to
end. The workflow below was validated on bench nodes spanning the designs
above — an ESP32-S31 Korvo-1 (Wi-Fi) and two ESP32-P4 nodes (Function EV
board, Ethernet; Unit PoE-P4, PoE) — with two targets, an ESP32-C3-LCD-Kit
and an ESP32-S3-VoCat: every compiled technology track of the
[Level 3 example](../examples/3-quick-hil-rig/README.md) was flashed through a
node and boot-verified over the network.

### Point the client at the node

```bash
CLUSTER=http://<node-address>        # no trailing slash — the client appends /api/v1/...
espbrew flash --cluster=$CLUSTER ...
```

Or export `ESPBREW_CLUSTER` once per session and drop the flag. A trailing
slash on the URL produces a double slash and 404s — the one URL mistake worth
naming.

### Check the bench before flashing

Two endpoints answer the questions a remote operator actually has:

- `GET /api/v1/devices` — the target inventory: chip, board model, and
  `target_connected`, so you know a board is really plugged in before you
  flash it.
- `GET /system/api/v1/system/status` — node firmware version, job status, and
  `uptime_s` + `last_reset_reason`. The last two matter more than they look: a
  node that crash-loops still answers HTTP between reboots, so a short uptime
  with a `panic` reset reason is how you see the crash loop without a UART
  cable. Reset reasons also include `wdt` (the firmware hung at runtime and
  the watchdog recovered it) — a node with a fresh `wdt` or `panic` reset may
  carry stale flash state, so restart it before trusting a flash result
  (see trap 2 below).

### Flash each technology through the node

The node abstracts the flashing protocol; how you name the firmware depends on
the technology:

| Technology | Command | What the client does |
|------------|---------|----------------------|
| ESP-IDF | `espbrew flash --cluster=$CLUSTER` (from the board directory) | auto-detects the project, the chip, and the bootloader / partition-table / app offsets |
| Arduino | `espbrew flash --cluster=$CLUSTER --bootloader <bl.bin> --partitions <pt.bin> --app <app.bin>` | flashes the three images at the standard offsets |
| TinyGo | `espbrew flash --cluster=$CLUSTER` (from the board directory) | writes the single image at 0x0 and infers the chip from the build artifact |
| Rust | `espbrew flash --cluster=$CLUSTER --fs 2MB` (from the board directory) | flashes partition table + app at the partition offset, preserving the existing bootloader; `--fs` names the target's flash size so the generated table fits |
| MicroPython | `espbrew flash --cluster=$CLUSTER --offset 0 <firmware>.bin` | flashes the full firmware image at 0x0 |

### Validated targets

| Target | Tracks flashed through the node and boot-verified |
|--------|---------------------------------------------------|
| ESP32-C3-LCD-Kit | ESP-IDF, Arduino, TinyGo, Rust, MicroPython |
| ESP32-S3-VoCat | ESP-IDF, Arduino, TinyGo, Rust |

MicroPython has no ESP32-S3-VoCat variant in the Level 3 example, so that
track is validated on the C3 only.

The Rust row names the flash size explicitly. espbrew resolves it in priority
order: the `--fs` flag, then `flash_size` in `espbrew.toml`'s device list, then
`CONFIG_ESPTOOLPY_FLASHSIZE` from the project's sdkconfig, then the chip
default (4 MB) with a visible warning.

The size that matters is the one the target's bootloader verifies against —
and the bootloader does not query the chip for it. It uses the flash size it
was built with, stamped into its image header at build time from the project's
sdkconfig. The ESP32-C3-LCDkit is the example: its physical flash is 4 MB, but
the Level 3 ESP-IDF project was built with 2 MB (the ESP-IDF default), so its
bootloader rejects any partition table larger than 2 MB — no matter what the
chip actually holds. A Rust project has no sdkconfig of its own, so on this
board pass `--fs 2MB` — or set `flash_size = "2MB"` once per board in
`espbrew.toml` — to match the bootloader on the board.

### Validated node hardware

| Node | Network | Target | Tracks boot-verified through the node |
|---|---|---|---|
| ESP32-S31 Korvo-1 | Wi-Fi | ESP32-C3-LCD-Kit | ESP-IDF, Arduino, TinyGo, Rust, MicroPython |
| ESP32-S31 Korvo-1 | Wi-Fi | ESP32-S3-VoCat | ESP-IDF, Arduino, TinyGo, Rust |
| ESP32-P4 Function EV board | Ethernet | ESP32-C3-LCD-Kit | ESP-IDF, Arduino, TinyGo, Rust, MicroPython |
| M5Stack Unit PoE-P4 | PoE + Ethernet | ESP32-C3-LCD-Kit | ESP-IDF, Arduino, TinyGo, Rust, MicroPython |

Every combination above survived a full flash-and-verify cycle. P4-based nodes
can still trip their watchdog after runtime hangs during long sessions — if a
node misbehaves, check its status and restart it before trusting a flash
result (trap 2 below).

### Verify the flash over the network

Reset the target and watch its console through the node's WebSocket stream:

```bash
espbrew target reset --cluster=$CLUSTER
espbrew monitor --cluster=$CLUSTER --reset --duration=15
```

Assert the markers your firmware prints — the Level 3 example prints
`BACKLIGHT_ON` and `MOTION_DRAWN`, and both arrive over the cluster monitor.
This is the remote equivalent of the
[real-hardware check](../examples/3-quick-hil-rig/README.md#validate) you run
with the board cabled to your machine.

For scripts and agents, every espbrew command takes `--progress`: `json`
emits one structured event per line on stdout (job submitted, per-image
progress, done, error), `lines` prints one plain line per state change, and
`off` stays silent. The animated bar is the default on a terminal; through a
pipe or in CI, espbrew switches to clean lines on its own.

### Give targets stable identities

USB renumbers ports on a replug, so a port name is not a board identity.
Register each target with an alias and chip in the node's config
(`espbrew device add <port> --alias <name> --chip <chip>`), and the bench
keeps referring to the same board across reboots and re-enumerations. The
[Level 3 example README](../examples/3-quick-hil-rig/README.md) shows the
commands for a two-board rig.

## Common traps at this level

1. **Network is not local USB.** Latency, reconnects, and Wi-Fi dropouts are
   real. Design the API to be idempotent and resumable; a dropped session must
   not leave a target half-flashed.
2. **A successful flash is not a booted board.** A flash command reports
   success when the write completed from the tool's point of view — not when
   the target actually boots. A flash can report success while the board
   boot-loops, because the write never landed or landed corrupted. The only
   proof is a reset with your markers on the console. If they do not arrive,
   treat the flash as failed and re-flash. If a node keeps reporting success on
   a boot-looping target, its flash worker may be in a bad state — check the
   node status (`uptime_s`, `last_reset_reason`), restart it, and retry.
3. **Power and data are separate.** A node's USB port powers the target; if
   you also control power, make sure a power cycle does not orphan the USB
   session.
4. **Some boards split power and data into different connectors.** The
   ESP32-S31-Korvo, for example, has a USB-A data port and a separate PWR
   connector. A cable in the PWR connector powers the board but gives no USB
   path, so the node reports `target_connected: false` and flashing fails
   with "no target connected". Before blaming the node or the cable, check
   which connector the cable is in, and confirm `target_connected` in the
   devices API before flashing.
5. **Firmware self-update risk.** Nodes that OTA themselves can brick if an
   update is interrupted. Keep a recovery path (physical reflash) for nodes.
6. **Identity vs. discovery.** Auto-discovery is convenient but can probe a
   busy port. Prefer explicit identity mapping for anything automated.
7. **Security.** A network-attached flasher can reflash any board it reaches.
   Segment the bench network, serve the cluster API over HTTPS, and
   authenticate clients — this matters more at Level 7 (regulated markets).

## What you gain

- A headless, remotely operable bench.
- Shared access across people and machines.
- The foundation for fleet-scale coordination (Level 5).

## Next

→ [Level 5: Fleet CI](5-fleet-ci.md) — scheduling, leasing, and retained
evidence across many benches.