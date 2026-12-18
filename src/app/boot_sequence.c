#include "boot_sequence.h"

const boot_step_t g_boot_sequence[BOOT_STEP_COUNT] = {
    { LED_COLOR_RED,   BOOT_STEP_ON_MS },
    { LED_COLOR_GREEN, BOOT_STEP_ON_MS },
    { LED_COLOR_BLUE,  BOOT_STEP_ON_MS },
};
