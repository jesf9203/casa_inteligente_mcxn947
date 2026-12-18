/*
 * Manejo de errores fatales: el firmware se detiene y lo indica con el LED
 * rojo parpadeando (la consola puede no estar disponible).
 */
#ifndef FAULT_H
#define FAULT_H

/* Deshabilita IRQ y hace parpadear el LED rojo a ~4 Hz para siempre, con espera
 * activa calibrada con SystemCoreClock (no depende de SysTick). Requiere leds_init(). */
void fatal_error(void) __attribute__((noreturn));

/* fault.c define además: void HardFault_Handler(void) -> fatal_error();
 * void __assert_func(const char *, int, const char *, const char *) -> fatal_error(). */

#endif /* FAULT_H */
