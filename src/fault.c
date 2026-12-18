#include "fault.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#include "drv/leds.h"
#include "fsl_device_registers.h"

/* Medio periodo del parpadeo: 125 ms encendido + 125 ms apagado = 4 Hz. */
#define FAULT_HALF_PERIOD_MS     125U
/* Ciclos aproximados por vuelta del bucle de espera (NOP + contador + salto).
 * El parpadeo es solo indicativo, no necesita precisión. */
#define FAULT_CYCLES_PER_LOOP    4U

void HardFault_Handler(void);

static void fault_busy_wait_ms(uint32_t ms)
{
    const uint32_t loops_per_ms = SystemCoreClock / 1000U / FAULT_CYCLES_PER_LOOP;

    for (uint32_t m = 0U; m < ms; m++) {
        for (uint32_t i = 0U; i < loops_per_ms; i++) {
            __NOP();   /* asm volatile: el compilador no elimina el bucle */
        }
    }
}

void fatal_error(void)
{
    bool on = true;

    __disable_irq();
    leds_all_off();

    for (;;) {
        leds_set(LED_COLOR_RED, on);
        on = !on;
        fault_busy_wait_ms(FAULT_HALF_PERIOD_MS);
    }
}

void HardFault_Handler(void)
{
    fatal_error();
}

/* Sustituye al __assert_func de newlib: el assert() del SDK (Debug) no arrastra
 * fiprintf ni stdio (ADR-06). */
void __assert_func(const char *file, int line, const char *func, const char *expr)
{
    (void)file;
    (void)line;
    (void)func;
    (void)expr;
    fatal_error();
}
