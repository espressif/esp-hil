# Howto — UART handling traps

The single most common source of "my HIL test is flaky / sees nothing / sees
garbage" is serial-console handling. This howto collects the traps and their
fixes; it is worth a read before building any rig.

## Trap 1: Which console does the firmware actually print to?

ESP32 chips expose **two** serial paths:

- **UART0** — the classic console, often wired to an external USB-UART bridge
  on devkits (and on many custom boards).
- **USB-Serial-JTAG** — a native USB peripheral on most modern chips
  (ESP32-S3, C3, C6, H2, P4, and others). On devkits it is usually the *same*
  USB connector you flash over.

**The trap:** firmware prints to one path; your test opens the other. You see
nothing, and it looks like a firmware crash.

**The fix:**

- Know your board's wiring. On a devkit, check which connector maps to
  USB-Serial-JTAG vs the UART bridge.
- On chips **without** USB-Serial-JTAG (original ESP32, S2, C2), you *must*
  use UART0 through an external bridge or a JTAG probe.
- Make console selection explicit in your test config rather than assuming.

## Trap 2: The console *switches* when you poll the port

This is the subtle one that bites HIL runners.

**The trap:** on chips with USB-Serial-JTAG, the firmware's console can follow
the USB connection. When the **host polls the USB port** (which a flasher or
monitor does to detect the board), the firmware's console may switch to
USB-Serial-JTAG — and a test that was reading UART0 suddenly sees nothing.

This is why HIL test firmware often pins its console: the test firmware prints
to a **single** console selected at build time, so the host polling the port
for flashing does not steal the output.

**The fix:**

- For HIL test firmware, **select the console explicitly** (build-time
  feature/config), not by auto-detection.
- If you use a console auto-switching mode, account for the switch: either
  read from the port the firmware will actually use after polling, or disable
  auto-switching in test builds.
- When a flasher and a monitor both touch the port, expect the console to
  move; design the runner around it (flash, then attach the monitor to the
  console the firmware now uses).

## Trap 3: Baud-rate mismatch

**The trap:** the ROM bootloader talks at a **high baud** (commonly 460800,
sometimes 115200) during flashing, while the **application** usually prints at
**115200**. If your monitor opens at the wrong baud, you get garbage or
nothing.

**The fix:**

- Use the baud your *application* prints at for monitoring (usually 115200).
- Let the flasher handle the bootloader baud automatically (esptool and
  idf.py do).
- If you write a custom runner, track the two phases separately:
  flashing (bootloader baud) vs monitoring (app baud).

## Trap 4: Port identity drift

**The trap:** `/dev/ttyUSB0`, `/dev/ttyACM0` (Linux) or `COM3` (Windows) can
change between replugs and reboots. An automated rig that targets a fixed port
will eventually flash the wrong board — or none.

**The fix:**

- Use **stable `by-id` paths**: `/dev/serial/by-id/<unique-per-board>` on
  Linux. These are keyed to the board's USB serial number, so a board keeps
  its identity regardless of the physical port.
- Map each `by-id` to a logical board name in your test config.
- On macOS, `/dev/cu.usbmodem*` names can also shift; prefer `by-uuid` or
  serial-number matching.

## Trap 5: Reset behavior and deep sleep

**The trap:**

- Some boards **reset into the bootloader** when DTR/RTS are toggled (the
  classic auto-reset circuit); others do not. Toggling the wrong lines can
  leave a board in the bootloader when you expected it to run.
- A board in **deep sleep** may not respond over JTAG at all. Waking it and
  reading results may require asserting the **EN (reset) line** and reading
  over UART.

**The fix:**

- Know your board's reset circuit (auto-reset via DTR/RTS vs manual EN button).
- For low-power/sleep tests, plan a reset path that works in the sleep state:
  EN-line reset + UART result readout, rather than assuming JTAG is alive.
- Make "reset the board" a first-class operation in your runner (power cycle
  or EN toggle), not an assumption.

## Trap 6: Under-powered USB banks

**The trap:** a bank of boards, especially with Wi-Fi radio active, draws
significant current. An under-powered hub causes **brownouts** that look
exactly like firmware crashes.

**The fix:**

- Use a **powered** USB hub and verify the total current budget.
- Measure brownouts (a board that reboots under radio load is usually power,
  not code).
- If boards share a hub with per-port power control, cycle power deliberately
  rather than letting brownouts do it randomly.

## Quick checklist

Before declaring a rig "working", confirm:

- [ ] You know which console (UART0 vs USB-Serial-JTAG) the firmware uses.
- [ ] Test firmware pins its console (no auto-switch stealing output).
- [ ] Monitor baud matches the application (not the bootloader).
- [ ] Boards are addressed by stable `by-id`, not volatile port names.
- [ ] Reset path works for the board's state (including deep sleep).
- [ ] USB hub is powered and within current budget.

Fix these six and most "flaky HIL" reports disappear.