/*
 * casa_inteligente: arranque y superloop (hito H1, firmware "hola").
 *
 * Secuencia: relojes y pines -> LEDs -> SysTick -> secuencia R/G/B ->
 * consola -> banner y "ready" -> superloop sin esperas.
 * La lógica de ocupación (house, command, line_reader) se integra en H2.
 */

#include <stdbool.h>
#include <stdint.h>

#include "app/boot_sequence.h"
#include "board.h"
#include "drv/console.h"
#include "drv/leds.h"
#include "drv/tick.h"
#include "fault.h"
#include "version.h"

/* Secuencia visual de arranque (REQ-001-08). Bloqueante a propósito: ocurre
 * antes de "ready", cuando aún no hay nada que atender (NFR-001-1). */
static void run_boot_sequence(void)
{
    for (uint32_t i = 0U; i < BOOT_STEP_COUNT; i++) {
        leds_show_only(g_boot_sequence[i].color);
        tick_delay_ms(g_boot_sequence[i].on_ms);
    }
    leds_all_off();
}

int main(void)
{
    const bool clocks_ok = BOARD_InitClocks();
    BOARD_InitPins();
    leds_init();

    if (!clocks_ok || !tick_init()) {
        fatal_error();
    }

    run_boot_sequence();

    if (!console_init()) {
        fatal_error();
    }
    (void)console_write_line(g_fw_version);
    (void)console_write_line("ready");

    for (;;) {
        console_service();
    }
}
