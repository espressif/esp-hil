# Level 7 — Long-term product support

**A shipped product that must be tested, secured, and supported for years —
in markets with legal duties.** This is the most capable setup:
the HIL fleet becomes not just a regression tool but the **evidence engine**
for compliance, security maintenance, and end-of-life support.

## When this level is right for you

- You **ship a product** to markets (EU, US, others) with **device-security
  and support obligations**.
- The product must be **maintained and tested for years** (security patches,
  regression protection, board revisions).
- You need **traceable evidence** that the device was tested, what was tested,
  and how vulnerabilities were handled.

## Why regulation changes the picture

Several regulatory regimes now impose duties that a test fleet is uniquely
placed to satisfy. (Names of regulations are given for orientation; confirm
current obligations with counsel — this is not legal advice.)

- **European Union**
  - **Cyber Resilience Act (CRA)** — products with digital elements must
    address security-by-design, vulnerability handling, and a **support
    period**; manufacturers must provide security updates and disclose
    actively exploited vulnerabilities. Test evidence and a documented
    vulnerability-handling process are part of the file.
  - **Radio Equipment Directive (RED)** — cybersecurity requirements for
    radio equipment, supported by harmonized standards (e.g. the EN 18031
    series). Networked radios (Wi-Fi/BLE/cellular) are in scope.
  - Sector regimes (e.g. machinery, medical) may add more.
- **United States**
  - **Cyber Trust Mark** (FCC) — a voluntary security-labeling program for
    consumer IoT; meeting its criteria implies a tested, documented security
    posture.
  - Sector rules (e.g. FDA for medical, FTC for connected devices) may apply.
- **Other markets** — UK PSTI, Singapore, Australia, and others are converging
  on similar device-security duties.

The common thread: **you must be able to show, for the life of the product,
that it was tested, that known vulnerabilities were handled, and that security
was maintained.** A HIL fleet that retains evidence is how you show it.

## What "sophisticated" looks like

### 1. The fleet as an evidence engine

Every run at Level 5 already produces: firmware digest, board identity, test
results, serial logs, verdict. At Level 7 you **retain and index** this as
compliance evidence:

- Immutable run records (what firmware, which board, which suite, when,
  verdict, logs).
- Traceability from a shipped unit's firmware digest to its test history.
- Regression history across product revisions and board hardware revisions.

### 2. Security testing in the loop

HIL is where **security testing becomes repeatable**:

- **Secure boot / flash encryption** validation on real silicon (efuse
  burn-in, rollback prevention) — automated across the fleet.
- **Vulnerability regression**: known-issue test cases re-run on every build.
- **Fuzzing / stress** on real interfaces (radio, USB, network) with power
  cycling and soak runs.
- **Secrets / provisioning** validation (per-device keys, attestation).

### 3. Board and firmware revision management

Over years, boards change (silicon stepping, BOM) and firmware changes. The
fleet must:

- Track **board hardware revisions** and route tests to the right profile.
- Support **multiple firmware branches** (LTS, maintenance, current) with
  per-branch test gates.
- Keep **health-check firmware** and test suites versioned and pinned, so a
  result is reproducible years later.

### 4. Support lifecycle & end-of-life

- Define a **support period** (per market/regulation) and keep a testable,
  documented process for security updates through it.
- Maintain a **vulnerability disclosure** handling process with evidence of
  triage and fix.
- Plan **end-of-life**: archive test evidence, document known limitations,
  and define when a board revision is retired from the fleet.

### 5. Vendor support considerations

If you are a vendor supporting customer products (or Espressif supporting
you):

- Provide **reference HIL methods** (this repo) so customers can reproduce
  your test claims.
- Publish **health-check and conformance firmware** for your chips/modules.
- Maintain **long-term toolchain and probe support** (flashing, debugging,
  efuse) across the support period.
- Offer a **bench-centric agent interface** so customers' automation (Level 6)
  works against your ecosystem without bespoke integration.

## Common traps at this level

1. **Evidence that can't be reproduced.** A test record without the firmware
   digest, suite version, and board profile is not evidence. Pin everything.
2. **Testing only the happy path.** Regulators care about vulnerability
   handling; include security-regression and failure-path tests.
3. **Treating compliance as a one-time gate.** Duties are continuous across
   the support period; the fleet must run continuously, not once.
4. **Board-revision drift.** A test profile that ignores hardware revisions
   produces results that don't transfer to new units.
5. **Ignoring end-of-life.** Evidence and process must survive the people and
   the hardware; archive and document deliberately.

## What you gain

- A defensible, queryable test-and-security history for the product's life.
- Repeatable security validation on real silicon.
- Alignment with EU/US/other device-security duties, and a support story
  customers and regulators can audit.

## Where this path ends

Level 7 is the end of the road: the HIL fleet is the product's **memory of
trust**. The same building blocks that carried you from a single desk board
(Level 2) now carry regulatory evidence — the architecture never changed,
only its scale and the weight of what it must prove.