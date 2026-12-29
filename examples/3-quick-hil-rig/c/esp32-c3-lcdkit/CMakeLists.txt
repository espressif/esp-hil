cmake_minimum_required(VERSION 3.16)

# ESP32-C3-LCDkit board project: a self-contained raylib demo, no BSP.
#
# The raylib component's flush-ready path calls portCHECK_IF_IN_ISR(), which
# the FreeRTOS port only defines for multi-core targets. The ESP32-C3 is
# single-core, so map it to the single-core equivalent here. This affects
# every single-core RISC-V target (C3, C6, H2).
add_compile_definitions(portCHECK_IF_IN_ISR=xPortInIsrContext)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(hello_esp32_c3_lcdkit)