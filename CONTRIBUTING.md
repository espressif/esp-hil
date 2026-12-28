# Contributing to esp-hil

Thank you for your interest in contributing. esp-hil is a curated reference
for setting up Hardware-in-the-Loop (HIL) testing in the Espressif ecosystem.
The goal is a reference that a developer can follow end-to-end.

We welcome corrections, missing traps, better step-by-step instructions, and
tool pointers.

## What belongs here

- **Methods**: step-by-step guidance for a specific HIL setup level (see the
  levels in [README.md](README.md)).
- **Howtos**: focused guides on recurring problems (UART handling, flashing
  protocols, health-check firmware).
- **Pointers**: curated tool references, grouped by the role a tool plays.
- **Glossary**: definitions of terms used across the repository.

What does *not* belong here: executable frameworks, orchestrators, or
general-purpose tool code. This repository is guidance — pointers, methods,
and howtos — with validated examples that demonstrate the methods (see
[`examples/`](examples/)).

## Editorial rules

1. **Verify before you publish.** Commands, flags, and code snippets must be
   tested against the current tool versions. Note the version or date when
   behavior may change.
2. **Write for the reader.** Address the reader as "you". Use inviting
   language, not commands ("this is a good place to start", not "read this
   first"). Keep sentences short; avoid stacking colons and dashes as
   separators.
3. **Stay in the Espressif ecosystem.** Focus on Espressif tools and open,
   reproducible methods. Community patterns are described by the role a
   component plays, not by brand, so the guidance stays durable as tools come
   and go.
4. **One level, one page.** Each method level answers: when this level is
   right for you, when to move up, what you need, setup steps, common traps,
   what you gain.
5. **Keep the glossary current.** If you introduce a term, define it in
   [glossary.md](glossary.md).

## Check links before submitting

Links are checked automatically on every pull request with
[lychee](https://github.com/lycheeverse/lychee). Run the same check locally
before submitting:

```bash
lychee --no-progress --include-fragments .
```

If a link is valid but fails due to a CAPTCHA challenge, IP blocking, or a
login requirement, mention it in your pull request so it can be added to
`.lycheeignore`.

## License

By contributing, you agree that your submissions will be licensed under the
same terms as this repository: documentation under [Creative Commons
Attribution 4.0 International (CC-BY 4.0)](LICENSE-CC-BY-4.0), example code
under the [Apache License, Version 2.0](LICENSE-APACHE) with an SPDX header
in each source file.