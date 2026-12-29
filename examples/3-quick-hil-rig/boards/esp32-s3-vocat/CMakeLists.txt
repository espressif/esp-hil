cmake_minimum_required(VERSION 3.16)

# ESP-VoCat board project: a self-contained raylib demo, no BSP.
#
# The ESP32-S3 is dual-core, so the raylib component's portCHECK_IF_IN_ISR
# path is fine as-is (the single-core RISC-V workaround the C3 board needs is
# not required here).
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(hello_esp32_s3_vocat)