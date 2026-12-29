# Level 6 — Agent-driven HIL

**Let AI agents operate the bench and run flash-test-fix loops.** Expose the
build-flash-monitor loop as typed, machine-readable tools so an AI agent can
build firmware, flash it, observe the result, and iterate — with a human in
the loop for decisions.

## When this level is right for you

- You already have Levels 2–5 working and want **automation on top**.
- You want an agent to **triage a failing run**, re-flash, re-run, and report.
- You want a **flash-test-fix loop** where the agent decides the next step
  based on what the board actually printed.

**Move up to Level 7 when:** the product must be supported for years with
security/support duties in regulated markets.

## The enabling primitive: a typed bench interface

The community convention (Espressif included) is **MCP-as-CLI-subcommand**:
your existing CLI grows an `mcp` subcommand that exposes its actions as typed
tools, rather than a standalone server. ESP-IDF ships exactly this.

### ESP-IDF Tools MCP server

ESP-IDF v6+ includes a local MCP server built into `idf.py`:

```sh
# Enable once
./install.sh --enable-mcp

# Start (stdio)
idf.py mcp-server
# or, with the ESP-IDF environment manager:
eim run "idf.py mcp-server"
```

It exposes:

- **Tools**: `set_target`, `build_project`, `flash_project`, `clean_project`,
  and **`monitor_device`** (the one that matters for HIL).
- **Resources**: `project://config`, `project://status`, `project://devices`.

### `monitor_device`: the agent's hands on the serial port

`monitor_device` runs a **scripted serial monitor session**:

- Commands: `expect`, `send`, `sleep`, `reset`, `bootloader`, `exit`.
- Every wait is bounded: `expect --timeout <seconds> <regex>`.
- Exit codes are meaningful: `0` = script finished, `110` = an expect pattern
  never appeared, `2` = invalid script.
- It returns a **log file path** (the agent reads/greps it rather than
  receiving a wall of text).

This is a complete **flash-test-assert** primitive: flash → scripted serial
stimulus → bounded assertion → verdict → log. An agent can loop on it.

### Driving a board bank

A rig holds several boards, so name the port every time. Pass `port`
explicitly to `flash_project` and `monitor_device`. Leave it off and the server
picks a port for you, which on a multi-board bench can mean the wrong board.
Confirm which chip sits behind each port first. [Level 3](3-quick-hil-rig.md)
covers the safety net: `esptool chip-id` per port and stable device naming.

`monitor_device` resets the chip when it opens the port, so a leading `reset`
in the script is redundant. Give every `expect` a timeout, so a silent board
fails the run instead of hanging it.

The [Level 3 example](../examples/3-quick-hil-rig/) is a concrete bench to
point an agent at. Each board prints a marker (`BACKLIGHT_ON`, then
`MOTION_DRAWN`) once it is up and rendering, which is exactly the assertion an
agent's flash-monitor-assert loop waits on. The health gate from Level 3 pairs
with it: an agent can flash the health-check firmware, assert its markers, and
quarantine a board that never comes up.

## Setup

### 1. Give the agent a typed interface

Either:

- Use the **ESP-IDF Tools MCP server** (project-centric: build/flash/monitor
  one project), or
- Expose your **fleet** (Level 5) as MCP tools (bench-centric: lease a target,
  flash an artifact, run a suite, collect a verdict). This is the gap most
  teams will want to fill themselves — see the note below.

### 2. Design the agent loop

A minimal autonomous loop:

```
1. build_project()            → artifact
2. flash_project(port)        → flashed
3. monitor_device(script)     → verdict + log path
     script:
       reset
       expect --timeout 10 "boot complete"
       expect --timeout 5  "sensor ok"
       exit
4. if exit code != 0:
     read log path → diagnose → adjust firmware or test → repeat
5. report verdict + evidence
```

### 3. Make results machine-readable

Agents parse structure, not prose. Ensure your test output is:

- **Structured** (NDJSON / JSON events, not English paragraphs).
- **Stable exit codes** (pass/fail/timeout distinguished).
- **Typed serial markers** where you control firmware (e.g. a result line the
  runner greps).

### 4. Bound the loop

- Cap iterations and wall-clock time.
- Require human approval for destructive actions (erase, reflash bootloader,
  power-cycle a shared bench).
- Log every agent action for audit (matters at Level 7).

## Common traps at this level

1. **Unbounded loops.** An agent that retries forever burns bench time and
   flash cycles. Cap iterations; escalate to a human.
2. **Prose-only output.** If the only signal is human-readable text, the agent
   will match on fragile substrings. Emit structure.
3. **No health gate before agent runs.** An agent testing a broken board will
   chase phantom failures. Gate on health first (Level 3/5).
4. **Destructive actions without approval.** Erase/reflash/power-cycle on a
   shared bench needs a human in the loop.
5. **Treating the agent as oracle.** The agent proposes; the *board* disposes.
   Verdicts come from real hardware results, not the agent's confidence.

## What you gain

- Faster triage: the agent reproduces, isolates, and re-tests without a human
  watching every step.
- A flash-test-fix loop that runs unattended within bounds.
- Higher leverage from the fleet you already built.

## Next

→ [Level 7: Long-term product support](7-long-term-product-support.md) —
multi-year maintenance and regulatory duties.