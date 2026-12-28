# Level 5 — Fleet CI

**Many boards, scheduled runs, and retained evidence.** At fleet scale you
need a coordinator that knows every bench and target, schedules jobs, prevents
collisions, and keeps a record of what was tested when — the raw material for
regression history and (later) compliance evidence.

## When this level is right for you

- You operate **multiple benches / nodes** (Level 4) and want one place to
  schedule and track runs.
- You need **scheduled or triggered regression** (nightly, pre-merge, per
  release).
- You must **prevent two jobs from using the same target** (mutual exclusion /
  leasing).
- You need **retained evidence**: which firmware, which board, which result,
  when — queryable later.

**Move up to Level 6 when:** you want AI agents to triage failures, re-run
tests, and drive the flash-test loop autonomously.

## The coordinator pattern

A fleet coordinator provides four things (the same shape appears across the
broader embedded-testing community, described here by role):

1. **Registry** — every bench (node) and every target (board) is known, with
   identity: chip, alias, location, capabilities.
2. **Scheduler** — maps a job (firmware artifact + test suite + required
   boards) onto matching, free targets.
3. **Leasing / mutual exclusion** — a job *leases* the targets it needs for
   its duration; nobody else can grab them. Leases may carry identity and
   policy (who may use which bench).
4. **Evidence store** — every run records the firmware digest, board
   identity, test results, serial logs, and a verdict. Retained for
   regression analysis and audit.

```
┌──────────────────────────────────────────────────────┐
│  Coordinator                                         │
│   registry · scheduler · leasing · evidence store    │
└───────┬───────────────────────────┬──────────────────┘
        │ leases                    │ evidence
        ▼                           ▼
┌──────────────┐             ┌──────────────┐
│ Bench A      │             │ Evidence DB  │
│ (nodes+      │             │ (runs, logs, │
│  targets)    │             │  verdicts)   │
└──────────────┘             └──────────────┘
┌──────────────┐
│ Bench B      │
│ (nodes+      │
│  targets)    │
└──────────────┘
```

## Setup

### 1. Define targets declaratively

Give every target a stable identity and a capability profile (chip, radios,
attached instruments). A job then requests *capabilities*, not physical ports:
"one esp32c6 with Wi-Fi" rather than "node 3, port 2".

### 2. Health-gate at scheduling time

Do not schedule consumer tests onto a target that has not passed its health
check. Make health a **scheduling precondition** (the board must be healthy to
be leaseable), and retire persistently failing boards from the pool. See
[health-check-firmware.md](../howtos/health-check-firmware.md).

### 3. Job definition

Describe a run as a declarative job: what to deploy (firmware artifact +
digest), how to flash it, which tests to run, on which capability-matched
targets, and what verdict means pass. Keep the job definition versioned with
your firmware so a run is reproducible.

### 4. CI integration

- Trigger runs from your CI (pre-merge, nightly, per-release).
- Build firmware in CI, hand the **artifact + manifest** to the fleet (the
  fleet flashes exactly that artifact and records its digest — it should not
  rebuild, or it can disagree with CI about "the same commit").
- Upload results and logs as CI artifacts; keep the evidence store as the
  long-term record.

### 5. Test pyramid placement

Decide what runs where, and escalate:

1. **Host tests** — pure logic, fastest, no hardware.
2. **Simulation** (Level 1) — boot + peripheral logic, no board.
3. **Single-board hardware** (Level 2) — driver/peripheral validation.
4. **Fleet regression** (this level) — multi-board, radio, power, soak.

Run the cheap layers first; reserve the fleet for what only real, multiple
boards can prove.

## Common traps at this level

1. **Rebuilding on the bench.** If the fleet compiles firmware itself, it can
   test something different from what CI built. Flash CI artifacts by digest.
2. **Leasing without expiry.** A crashed job that never releases a lease
   starves the pool. Use lease timeouts and a reclaim path.
3. **Health as an afterthought.** Without health gating, broken boards
   generate phantom regressions that erode trust in the whole fleet.
4. **Evidence that isn't queryable.** Logs on ephemeral runners are lost.
   Retain verdicts + board identity + firmware digest, not just raw text.
5. **One giant suite.** Running everything on the fleet is slow and wasteful.
   Push coverage down the pyramid; keep fleet runs focused.

## What you gain

- Scheduled, collision-free regression across a fleet.
- Reproducible runs (artifact digest + job definition + board identity).
- A queryable evidence base for regressions and, later, compliance.

## Next

→ [Level 6: Agent-driven HIL](6-agent-driven-hil.md) — let AI agents operate
the bench and triage failures.