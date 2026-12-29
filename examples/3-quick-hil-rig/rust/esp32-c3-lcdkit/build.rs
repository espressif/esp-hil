// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

fn main() {
    // Linker script provided by esp-hal for RISC-V targets.
    println!("cargo:rustc-link-arg-bins=-Tlinkall.x");
}