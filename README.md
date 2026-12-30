# esp-hil

**Hardware-in-the-Loop (HIL) testing guidance for the Espressif ecosystem.**

This repository is a curated reference for Espressif customers and the
community. It provides guidance on how to set up HIL testing for ESP32
firmware. The scope spans from a no-hardware simulation loop to a multi-year,
compliance-backed product test program.

> **Work in progress.** This repository is under active development and the
> content is being updated as methods are validated on real benches.

## What this repository is, and what it is not

**It is** a set of pointers, methods, and step-by-step howtos for building
Hardware-in-the-Loop test setups. It helps you pick the approach that fits
your project and shows you how to build it.

**It is not** a framework, library, or orchestrator. It is guidance, kept
current as the ecosystem moves — and each method comes with validated
examples that demonstrate it works.

## Which level do you need?

Every project starts simple. As scale, risk, and regulatory pressure grow,
you move up to a more capable setup. Each level builds on the one before it
and tells you *when* to move up.

| Level | Name | You have… | Typical user |
|-------|------|-----------|--------------|
| [1](methods/1-simulation-first.md) | **Simulation-first** | No board yet / early bring-up | Solo dev, CI smoke tests |
| [2](methods/2-single-board-hil.md) | **Single-board HIL** | One devkit on your desk | Small project, driver dev |
| [3](methods/3-quick-hil-rig.md) | **Quick HIL rig** | A bank of boards + a host | Growing team, regression |
| [4](methods/4-network-bench.md) | **Network bench** | Boards on the network, remote | Multiple rooms/sites, labs |
| [5](methods/5-fleet-ci.md) | **Fleet CI** | Many boards, scheduled runs | Product team, QA |
| [6](methods/6-agent-driven-hil.md) | **Agent-driven HIL** | AI agents operating the bench | Automation-forward teams |
| [7](methods/7-long-term-product-support.md) | **Long-term product support** | Years of maintenance + legal duties | Shipped product, regulated markets |

## Start here

- **Don't know where you fit?** → [choosing-your-path.md](choosing-your-path.md)
  (a decision guide by situation).
- **New to HIL?** → read [glossary.md](glossary.md) first.
- **Hitting serial/UART problems?** → [howtos/uart-handling-traps.md](howtos/uart-handling-traps.md)
  (the most common source of "my HIL test is flaky").
- **Flashing over the network?** → [howtos/flashing-protocols.md](howtos/flashing-protocols.md).
- **Flashing across languages, or where espbrew fits (and where it does not)?** →
  [howtos/flashing-toolchains.md](howtos/flashing-toolchains.md).
- **Want boards to prove themselves before tests?** →
  [howtos/health-check-firmware.md](howtos/health-check-firmware.md).

## What each method file contains

1. **When this level is right for you** (and when to move up).
2. **What you need** (hardware, software, skills).
3. **Setup steps** (concrete and reproducible).
4. **Common traps** at this level.
5. **What you gain** and **what to do next**.

## Pointers

Curated tool references live in [pointers/tools.md](pointers/tools.md),
grouped by role (test harness, flashing, simulation, bench coordination,
agent interface).

## Contributing

Corrections, missing traps, and better step-by-step instructions are welcome.
The goal is a reference that a developer can follow end-to-end. See
[CONTRIBUTING.md](CONTRIBUTING.md) for editorial rules and the link-check
workflow.

## License

The documentation is licensed under the [Creative Commons Attribution 4.0
International](https://creativecommons.org/licenses/by/4.0/) license (CC-BY
4.0). See [LICENSE-CC-BY-4.0](LICENSE-CC-BY-4.0) for the full text.

The example code is licensed under the Apache License, Version 2.0, the same
license as ESP-IDF. See [LICENSE-APACHE](LICENSE-APACHE) for the full text.
Each source file carries its SPDX identifier.