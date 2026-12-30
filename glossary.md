# Glossary

Definitions of the terms used across esp-hil. If you are new to
Hardware-in-the-Loop testing, this is a good place to start.

## Core concepts

**Hardware-in-the-Loop (HIL)**
A testing approach where software is exercised against **real hardware** as
part of the test loop, rather than only in simulation. The test harness treats
the physical board (and its environment) as a component it can stimulate and
measure.

**DUT (Device Under Test)**
The board (or chip) whose firmware is being tested. In multi-board tests, one
DUT may be stimulated by, or talk to, another.

**Test app**
An ESP-IDF project built specifically to be flashed and tested, rather than
shipped. Contains test cases and the code under test.

**Target test**
A test that runs **directly on the ESP chip** (as opposed to a *host test*,
which runs on the PC). ESP-IDF target tests are typically driven from a host
via pytest.

**Host test**
A test that runs on the development machine (PC/laptop/CI runner), often with
hardware abstracted or mocked. Fastest layer; use it first.

## The bench

**Bench / rig**
The physical test setup: boards, USB hub, power control, cabling, and the host
that drives them.

**Board bank**
Multiple boards connected to one host (usually via a powered USB hub), tested
together.

**Power cycling**
Turning a board's power off and on from the host (via a switched USB port,
relay, or PDU). Makes a wedged board recoverable without a human.

**Exporter / bench agent**
A machine attached to the physical bench that owns the serial/power/USB ports
and exposes them to a coordinator over the network.

**Coordinator / controller**
The service that knows all benches and targets, schedules jobs, and enforces
mutual exclusion (leasing).

**Leasing**
Reserving the targets a job needs for its duration, so no other job grabs
them. May carry identity and access policy.

**Node (network flasher)**
A small network-attached board (e.g. an ESP32 with USB host + Ethernet) that
flashes, monitors, and power-cycles the *target* boards plugged into it, over
the network. See Level 4.

**PoE (Power over Ethernet)**
Carrying power and data on one Ethernet cable. A **PoE switch** supplies power
from its port; a **PoE injector** (midspan) is a small box inserted between an
ordinary switch and the device, adding power to the cable. PoE lets a network
flasher node run with a single cable — no separate power supply at the bench.

**Target (board)**
In the node/target naming: the board under test plugged into a node's USB port
(not to be confused with "target chip" = the MCU architecture).

## Health & evidence

**Health check**
A precondition test that proves a board (and the rig around it) is fit to test
on — boot, serial, flash persistence, reset, radio, GPIO. Gates consumer
tests.

**Health-check firmware (canary)**
A small, standalone firmware flashed to a board to run its health check.
Kept separate from application firmware so a health failure is never a
consumer's regression.

**Quarantine**
Removing a failing board from the testable pool until it passes health again.

**Evidence**
The retained record of a test run: firmware digest, board identity, suite
version, results, logs, verdict. The basis for regression analysis and
compliance.

## Protocols & interfaces

**esptool protocol**
The foundational UART/USB flashing protocol (sync, stub loader,
write/read/erase flash). Implemented by `esptool.py`.

**UART download mode**
The ROM bootloader state a board enters at reset (with the right boot straps)
to accept flashing over UART.

**USB-Serial-JTAG**
A native USB peripheral on most modern ESP32 chips, providing both a serial
console and a JTAG debug interface over one USB connector.

**`socket://`**
An esptool port specifier that drives a serial port exposed as a TCP server —
used to flash/interact with simulated or remotely-bridged targets.

**OTA (over-the-air)**
Updating a running device's firmware over the network (HTTP(S), MQTT) without
a physical connection. Requires already-running compatible firmware.

**MCP (Model Context Protocol)**
An open standard that lets AI agents call external services through typed
tools. The convention in this space is **MCP-as-CLI-subcommand**: your CLI
grows an `mcp` subcommand exposing its actions.

**`monitor_device`**
An ESP-IDF MCP tool that runs a scripted serial monitor session (expect/send/
reset/exit, bounded timeouts, meaningful exit codes, log-file output) — the
agent's hands on the serial port.

## Levels 1–7

**Level 1–7**
The progression from simulation-first (no board) to long-term product support
(multi-year, compliance-backed). See [README](README.md) and
[choosing-your-path](choosing-your-path.md).

**Moving up a level**
Changing your setup as your needs grow. Each level tells you when it makes
sense to move up.

## Regulatory (Level 7)

**CRA (Cyber Resilience Act)**
EU regulation imposing security-by-design, vulnerability-handling, and support
period duties on products with digital elements.

**RED (Radio Equipment Directive)**
EU directive covering radio equipment, including cybersecurity requirements
supported by harmonized standards (EN 18031 series).

**Cyber Trust Mark**
A US (FCC) voluntary security-labeling program for consumer IoT devices.

**Support period**
The timeframe (often mandated by regulation) during which a manufacturer must
provide security updates and maintain the product.

> Regulatory names are given for orientation only. Confirm current
> obligations with counsel; esp-hil is not legal advice.