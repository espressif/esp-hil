// SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
//
// SPDX-License-Identifier: Apache-2.0

fn main() {
    // Linker script provided by esp-hal for Xtensa targets.
    println!("cargo:rustc-link-arg=-Tlinkall.x");
}