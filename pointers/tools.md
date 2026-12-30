# Pointers — Tools by role

Curated references for building each level of HIL setup. Grouped by
the **role** a tool plays, so you can find the right component for what you
are building. Espressif-ecosystem tools come first; a short list of community
patterns follows.

## Test harness (where you write tests)

| Tool | Role | Level |
|------|------|-------|
| **pytest-embedded** (Espressif) | pytest plugin family for embedded target testing; services for esp/idf/serial/qemu/wokwi/espemu/jtag; multi-DUT support | 2–5 |
| **Unity** (Espressif component) | On-target C unit-test framework used by ESP-IDF components | 2 |
| **embedded-test** (probe-rs org) | On-target Rust test harness (runs on the device, coordinated by probe-rs) | 2 |
| **esp-hal `hil-test` / `hil-test-radio`** | Reference Rust HIL suites for ESP32 (incl. two-board radio tests) | 2–3 |

## Flashing & serial (moving bits to/from the board)

| Tool | Role | Level |
|------|------|-------|
| **esptool** (Espressif) | The foundational UART/USB flashing protocol implementation | 2+ |
| **espflash** | Rust flasher/monitor with a serial-based HIL test runner | 2–3 |
| **esp-idf-monitor** | ESP-IDF serial monitor; basis of the `monitor_device` MCP tool | 2+ |
| **probe-rs** | Debug-probe library/tools; flashing + running for the Rust test path | 2 |
| **esp-prog** | Espressif JTAG probe (for chips without USB-Serial-JTAG) | 2 |

## Simulation (same interface, no board)

| Tool | Role | Level |
|------|------|-------|
| **esp-emu** (Espressif) | Official ESP32-series emulator; runs the real firmware image; UART injection, UART1 TCP bridge, reset control | 1 |
| **pytest-embedded-espemu** | Run pytest target tests on esp-emu, no hardware | 1 |
| **Wokwi** | Browser/cloud simulator with CI, CLI, agent skills, and an MCP server | 1 |
| **pytest-embedded-wokwi** | Run pytest target tests on Wokwi | 1 |

## Bench coordination (bench agents & coordinator)

| Tool / pattern | Role | Level |
|------|------|-------|
| **espbrew** (cluster + node) | ESP32 cluster flashing over TCP/IP (HTTP/HTTPS): leader/peer nodes, job queue, USB-hub power control, monitoring, camera snap, Wokwi backends | 3–5 |
| **espbrew-node** | Network-attached USB flasher *firmware*: flashes/monitors/restarts target boards over Ethernet or Wi-Fi, OTA self-update | 4 |
| **Open-source bench-coordination frameworks** | The broader embedded community maintains coordinator + exporter + leasing frameworks that speak to many boards; several now support ESP32 via esptool/JTAG drivers. Evaluate before building your own coordinator. | 5 |

## Health & precondition

| Tool / pattern | Role | Level |
|------|------|-------|
| **Health-check firmware pattern** | Standalone, digest-pinned firmware that proves a rig is fit to test on (boot/serial/flash/reset/radio/GPIO). See [health-check-firmware.md](../howtos/health-check-firmware.md) | 3+ |
| **Device health states** | Treat board health as a scheduling input; retire persistently failing boards | 5 |

## Agent interface (MCP)

| Tool | Role | Level |
|------|------|-------|
| **ESP-IDF Tools MCP server** (`idf.py mcp-server`) | Local stdio MCP: `set_target`, `build_project`, `flash_project`, `clean_project`, `monitor_device`; resources `project://config|status|devices` | 6 |
| **Espressif Documentation MCP** (remote) | Semantic search over Espressif docs for AI agents | 6 |
| **Wokwi MCP + agent skills** | Simulate/test/debug firmware via MCP and skills | 1, 6 |
| **MCP-as-CLI-subcommand convention** | The community pattern: grow an `mcp` subcommand on your existing CLI rather than a standalone server | 6 |

## Bench hardware (commodity)

| Item | Role | Level |
|------|------|-------|
| **Powered USB hub** (per-port switching preferred) | Board bank + power cycling | 3 |
| **USB relays / controllable PDU** | Coarse power control when the hub lacks per-port switching | 3 |
| **Network-attached flasher boards** | Remote bench nodes (ESP32 with USB host + Ethernet/Wi-Fi) | 4 |
| **Stable device naming** | `/dev/serial/by-id` symlinks so boards keep identity across replugs | 3+ |

## Choosing where to start

- **No board yet?** Simulation row (esp-emu / Wokwi).
- **One board?** Test harness + flashing rows.
- **A bench?** Add bench hardware + health pattern.
- **Remote / shared?** Bench coordination (espbrew / community frameworks).
- **Fleet + agents?** Agent interface row.

See [../choosing-your-path.md](../choosing-your-path.md) for the situation →
level decision guide.