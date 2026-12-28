# Choosing Your Path

A decision guide. Answer a few questions about your situation and jump to the
matching level. You can always start simple and move up later — every level
builds on the one before it.

## Decision flow

```
Do you have a physical ESP32 board connected to a machine you control?
│
├─ NO  ──────────────────────────────► Level 1: Simulation-first
│       (early bring-up, CI smoke tests, no hardware yet)
│
└─ YES
   │
   ├─ Is one board enough, and do you run tests by hand / locally?
   │  └─ YES ────────────────────────► Level 2: Single-board HIL
   │
   ├─ Do you need several boards, power cycling, or unattended runs?
   │  └─ YES ────────────────────────► Level 3: Quick HIL rig
   │
   ├─ Are boards in another room/site, or must a host reach them over TCP/IP?
   │  └─ YES ────────────────────────► Level 4: Network bench
   │
   ├─ Do you need scheduled runs across many boards, with CI evidence?
   │  └─ YES ────────────────────────► Level 5: Fleet CI
   │
   ├─ Do you want AI agents to drive the flash-test loop?
   │  └─ YES ────────────────────────► Level 6: Agent-driven HIL
   │
   └─ Are you shipping a product that must be supported for years,
      with security/support duties in EU/US/other markets?
      └─ YES ────────────────────────► Level 7: Long-term product support
```

## By situation

| Your situation | Start at | Why |
|----------------|----------|-----|
| "I'm writing my first ESP32 app and have no devkit yet." | **Level 1** | Run firmware in a simulator; catch logic bugs before hardware exists. |
| "My CI should at least smoke-test that firmware builds and boots." | **Level 1 → 2** | Simulate boot in CI; add one real board as the first hardware gate. |
| "I'm developing a driver and need to see it work on real silicon." | **Level 2** | One devkit over USB-Serial-JTAG; `pytest`/`cargo test` loop. |
| "Tests pass on my desk but I suspect timing/power/radio issues." | **Level 3** | A rig adds power cycling, multiple boards, and health gating. |
| "The boards live in a lab I can't sit at." | **Level 4** | Network-attached flasher nodes; flash/monitor over TCP/IP. |
| "We ship weekly and need regression evidence across models." | **Level 5** | Fleet coordination, scheduling, retained test evidence. |
| "We want an agent to triage failures and re-run tests." | **Level 6** | Expose the bench to AI agents via a typed interface. |
| "We're entering a regulated market and must support this for years." | **Level 7** | Traceable test history, security testing, support lifecycle. |

## The most common hurdle: simulation → hardware

Teams often prototype in simulation (Level 1) and then stall when moving to
real hardware, because serial/UART handling, power control, and device naming
become real problems. The bridge is deliberately small:

- **Level 2** teaches the single-board hardware loop and the UART traps that
  bite everyone (see [uart-handling-traps.md](howtos/uart-handling-traps.md)).
- **Level 3** shows how to build a rig *quickly* with commodity parts and
  avoid the usual traps.
- **Level 4** moves the bench onto the network with an auxiliary board, which
  is the recommended pattern once distance or scale enters the picture.

If you are stuck between "simulation was easy" and "hardware is painful,"
that is expected — read Level 3's traps section before building anything.