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

## Common traps at this level

1. **Network is not local USB.** Latency, reconnects, and Wi-Fi dropouts are
   real. Design the API to be idempotent and resumable; a dropped session must
   not leave a target half-flashed.
2. **Power and data are separate.** A node's USB port powers the target; if
   you also control power, make sure a power cycle does not orphan the USB
   session.
3. **Firmware self-update risk.** Nodes that OTA themselves can brick if an
   update is interrupted. Keep a recovery path (physical reflash) for nodes.
4. **Identity vs. discovery.** Auto-discovery is convenient but can probe a
   busy port. Prefer explicit identity mapping for anything automated.
5. **Security.** A network-attached flasher can reflash any board it reaches.
   Segment the bench network, serve the cluster API over HTTPS, and
   authenticate clients — this matters more at Level 7 (regulated markets).

## What you gain

- A headless, remotely operable bench.
- Shared access across people and machines.
- The foundation for fleet-scale coordination (Level 5).

## Next

→ [Level 5: Fleet CI](5-fleet-ci.md) — scheduling, leasing, and retained
evidence across many benches.