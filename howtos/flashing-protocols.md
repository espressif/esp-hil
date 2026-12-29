# Howto — Flashing protocols (including over the network)

How firmware gets onto an ESP32, and which protocols apply when the bench is
on a network. Use this when choosing a flashing path for a rig (Level 3+), a
network bench (Level 4), or an agent-driven loop (Level 6).

## The local protocols (board attached by USB/UART)

### 1. UART download protocol (esptool)

The foundational protocol. A board in **UART download mode** (ROM bootloader)
speaks a serial packet protocol:

- Enter download mode by holding the right boot straps at reset (or by
  auto-reset circuitry toggling DTR/RTS).
- The ROM syncs, then (usually) loads a **stub loader** into RAM for faster
  flashing; `--no-stub` uses the ROM loader directly.
- `write_flash`, `read_flash`, `erase_region`, `flash_id`, `chip_id`, etc.

`esptool.py` implements this; `idf.py flash` and most flashers wrap it. This
is the protocol a **network flasher node** drives over its USB port to the
target.

### 2. USB-Serial-JTAG / DFU

On chips with the native USB-Serial-JTAG peripheral, flashing can go over USB
without a separate UART bridge. Some chips also support **DFU** (Device
Firmware Upgrade) over USB. `idf.py flash` and esptool handle these
automatically when the device enumerates as such.

### 3. JTAG / probe-rs (Rust path)

For Rust firmware tested with `embedded-test`, **probe-rs** flashes and runs
over JTAG (USB-Serial-JTAG or an external probe). This is flashing as part of
the test run rather than a separate step.

## The network protocols (board not on local USB)

When the bench is remote (Level 4) or the target is simulated, "flashing"
travels over the network. The options:

### A. Flasher-node abstraction (recommended for real boards)

The central host does **not** speak a raw flashing protocol to the board.
Instead it sends a **flash job** to a network-attached flasher **node**
(Level 4), which performs the UART/esptool flash over its local USB port to
the target.

- The node exposes a cluster API over TCP/IP (HTTP/HTTPS, WebSocket for
  live streams); the host issues "flash this artifact to target X".
- The node handles the esptool protocol, busy-port retries, and reporting.
- **Why this shape:** the flashing protocol stays local to the board; the
  network carries only jobs and results. This is resilient (a dropped network
  session does not half-flash a board) and keeps the bench network simple.

### B. `socket://` — esptool over a TCP bridge

esptool can drive a **serial port exposed as a TCP server** via
`socket://host:port`. This is used to flash and interact with **simulated**
targets:

```sh
# Emulator exposes UART0 as a TCP server and enters download mode
esp-emu --chip esp32c3 --firmware build/merged_flash.bin \
        --strap-mode 0x02 --uart-tcp 127.0.0.1:5555

# esptool / espefuse / idf.py flash drive it over the socket
esptool.py -p socket://localhost:5555 --chip esp32c3 \
  --before no-reset --after no-reset write_flash 0x100000 build/myapp.bin

ESPPORT=socket://localhost:5555 idf.py flash
```

Notes:

- `--strap-mode 0x02` puts the emulated chip into UART download mode at reset
  (otherwise it boots normally from flash).
- Both stub-flasher and `--no-stub` (ROM-loader) modes work; only
  `--before no-reset --after no-reset` are required in this bridged setup.
- Verified across the current chip lineup by the emulator's own docs.
- The same `socket://` pattern mirrors the QEMU-Espressif workflow, so
  tooling familiarity transfers.

**Use `socket://` when:** you want the *real* esptool/idf.py flashing flow
against a simulated or remotely-bridged target — e.g. testing your flashing
automation itself, or driving a board whose UART is bridged to TCP by a node
that exposes it as a socket.

### C. OTA (over-the-air) — flashing a running device

Once firmware is running and has network connectivity, updates can be applied
**in the field or on the bench** without a physical connection:

- ESP-IDF provides OTA over HTTP(S), MQTT, and other transports
  (e.g. `esp_https_ota`, OTA over MQTT).
- A network bench can use OTA to update a target that is already provisioned,
  avoiding a physical flash for every iteration.
- **Caveat:** OTA requires the device to already be running compatible
  firmware and to be reachable; it is not a recovery path for a bricked board.
  Keep a physical flash path (A or B) for recovery and first bring-up.

### D. Boot-over-network (TFTP/NFS) — bring-up and kernel-style flows

For bring-up and advanced flows, a board can **boot images over the network**
(TFTP/NFS) rather than flashing them into SPI flash first. This is common in
the broader embedded world for rapid iteration and for targets whose flash is
slow or worn. On ESP32 it is less common than A–C, but the pattern (network
carries the image, board boots it) is the same and worth knowing when
designing a fleet that must image many boards quickly.

## Choosing a protocol

| Situation | Recommended path |
|-----------|------------------|
| Board on local USB/UART | esptool / `idf.py flash` (UART or USB-Serial-JTAG) |
| Rust firmware, JTAG test loop | probe-rs (flashing inside `cargo test`) |
| Real board on a remote bench | **Flasher-node abstraction (A)** — node does esptool over local USB |
| Simulated target, want real flashing flow | **`socket://` (B)** |
| Provisioned device, iterative updates | **OTA (C)** over HTTP(S)/MQTT |
| Rapid multi-board imaging, bring-up | Boot-over-network (D) where supported |

## Network-bench design rules

Whatever protocol you pick, a network bench should preserve:

1. **Idempotent, resumable jobs.** A dropped network session must not leave a
   target half-flashed. Re-run, don't corrupt.
2. **Busy-port tolerance.** Retry through the brief window when a boot-log
   probe or USB re-enumeration holds the port.
3. **Artifact digests.** Flash the exact CI-built artifact and record its
   digest; never rebuild on the bench.
4. **Serial port locking.** Two jobs must never grab the same target.
5. **Recovery path.** Keep a physical/UART flash route (A) even when OTA (C)
   is the daily driver, so a bad OTA is recoverable.
6. **Security.** A network flasher can reflash anything it reaches. Segment
   the bench network, serve the API over HTTPS, and authenticate clients
   (critical at Level 7).

## See also

- [Level 4: Network bench](../methods/4-network-bench.md) — the node pattern.
- [flashing-toolchains.md](flashing-toolchains.md) — which tool flashes which
  language, and where espbrew fits (and where it does not).
- [uart-handling-traps.md](uart-handling-traps.md) — console/baud/reset traps
  that apply to every flashing path.