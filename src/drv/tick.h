/*
 * Base de tiempo: SysTick a 1 kHz. Es la única interrupción del firmware
 * (NFR-001-6).
 */
#ifndef TICK_H
#define TICK_H

#include <stdbool.h>
#include <stdint.h>

/* SysTick = SystemCoreClock/1000 (1 kHz), prioridad mínima. false si SysTick_Config falla. */
bool     tick_init(void);
/* ms desde tick_init; desborda a los ~49,7 días (usar resta sin signo). Lectura atómica. */
uint32_t tick_now_ms(void);
/* Espera activa (__WFI entre ticks). SOLO para la secuencia de arranque (NFR-001-1). */
void     tick_delay_ms(uint32_t ms);

#endif /* TICK_H */
