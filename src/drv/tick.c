#include "drv/tick.h"

#include "fsl_device_registers.h"

#define TICK_HZ  1000U

/* Lo escribe solo la ISR; el lazo lo lee con una carga de 32 bits, que en
 * Cortex-M33 es atómica, así que no hace falta sección crítica. */
static volatile uint32_t s_ms;

void SysTick_Handler(void);

void SysTick_Handler(void)
{
    s_ms++;
}

bool tick_init(void)
{
    s_ms = 0U;
    /* SysTick_Config programa la prioridad mínima ((1 << __NVIC_PRIO_BITS) - 1)
     * y arranca el contador con el reloj del núcleo. Devuelve 0 si va bien. */
    return SysTick_Config(SystemCoreClock / TICK_HZ) == 0U;
}

uint32_t tick_now_ms(void)
{
    return s_ms;
}

void tick_delay_ms(uint32_t ms)
{
    const uint32_t start = tick_now_ms();

    while ((uint32_t)(tick_now_ms() - start) < ms) {
        /* Solo durante el arranque: aquí todavía no hay UART que atender. */
        __WFI();
    }
}
