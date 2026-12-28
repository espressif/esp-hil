# AGENTS.md

Instructions for AI agents working in the esp-hil repository.

esp-hil is a curated reference for Hardware-in-the-Loop (HIL) testing in the
Espressif ecosystem: pointers, methods, howtos, and validated examples.
The docs have no build or test suite; the only automated check is link
validation (lychee). Examples under `examples/` have their own per-language
GitHub Actions workflows. Humans: start with `README.md`; contributors: read
`CONTRIBUTING.md`.

## Where things live

| Path | What it holds |
| --- | --- |
| `README.md` | entry point: what the repo is/is not, level table, start-here links |
| `choosing-your-path.md` | situation → level decision guide |
| `methods/1-7` | the seven levels, simulation-first → long-term product support |
| `howtos/` | focused guides: uart-handling-traps, flashing-protocols, health-check-firmware |
| `pointers/tools.md` | curated tool references, grouped by role |
| `examples/` | validated examples, one dir per method level, per-language subdirs |
| `glossary.md` | definitions of terms used across the repo |
| `.github/workflows/check-links.yml` | lychee link check (PR, push, weekly cron) |
| `CONTRIBUTING.md` | editorial rules for human contributors |

## Rules

- **Guidance first, no orchestrator.** This repo holds guidance. Do not add
  executable frameworks or general-purpose tool code. Validated examples
  under `examples/` are the exception: each is self-contained and
  demonstrates one method.
- **Espressif ecosystem focus.** Name Espressif tools and open, reproducible
  methods. Describe community coordination patterns by the role a component
  plays, not by brand. Do not add competitor chip-vendor or
  test-equipment trademarks; do not announce that avoidance in reader-facing
  text.
- **Writing style.** Second person "you"; inviting language, not commands;
  short sentences; no stacked colons/dashes as separators. No internal
  analysis artifacts in reader-facing text (e.g. "gradient", "graduate",
  "situation-aware", "Wardley", "8-layer", "layer N").
- **Verify commands.** Every command, flag, and snippet must be checked
  against current tool versions before it goes in. esp-hil's value is
  curation: unverified instructions are worse than none.
- **Method file shape.** Each level answers: when this level is right for
  you, when to move up, what you need, setup steps, common traps, what you
  gain.
- **Glossary discipline.** New term introduced → define it in `glossary.md`.
- **Check links before finishing any change:**

  ```bash
  lychee --no-progress --include-fragments .
  ```

## Editing this file

Every agent loads this file on every task, so each line costs every run.
Add a line only if agents get something wrong without it. Put detail in
`CONTRIBUTING.md` or the relevant method file, never here. Keep this file
under 80 lines.