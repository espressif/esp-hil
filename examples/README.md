# Examples

Validated, stand-alone examples for the methods in this repository. Each
example proves that a documented method works: it contains everything needed
to run it (firmware, scripts, configuration) and a README explaining what it
validates and how to run it locally.

Every example has its own GitHub Actions workflow, triggered when the
example's code changes or manually from the Actions tab. Examples that cover
several technologies have one workflow per technology, so a break in one
toolchain cannot mask the results of another.

| Example | Validates | Scenario |
|---------|-----------|----------|
| [1-simulation-hello-world](1-simulation-hello-world/) | [Level 1: Simulation-first](../methods/1-simulation-first.md) | hello world in C, Rust, TinyGo, Arduino, and MicroPython on real ESP32-C3 hardware, esp-emu, and Wokwi |
| [2-single-board-hil](2-single-board-hil/) | [Level 2: Single-board HIL](../methods/2-single-board-hil.md) | Wi-Fi scan in C on a real ESP32-C3 board, esp-emu, and Wokwi — host-driven reset, capture, and assertion |
| [3-quick-hil-rig](3-quick-hil-rig/) | [Level 3: Quick HIL rig](../methods/3-quick-hil-rig.md) | color-bar-and-ball display demo across an ESP32-C3-LCDkit and an ESP-VoCat rig in ESP-IDF (raylib), Rust no_std (esp-hal), Arduino, MicroPython, and TinyGo, flashed through espbrew, checked on real hardware, esp-emu, and Wokwi |

Example directories are numbered by the method level they validate, so they
sort in the same order as [methods/](../methods/).