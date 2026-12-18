#pragma once

// Keep the SKR Pico pinout and TMC2209 UART address mapping.
#define BOARD_BTT_SKR_PICO_10
#include "btt_skr_pico_10_map.h"

// E0 drives a pump without a limit switch. Keep E0-STOP for macro 2.
#undef M3_LIMIT_PIN
#define AUXINPUT1_PIN 16
