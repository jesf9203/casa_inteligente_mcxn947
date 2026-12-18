/*
 * Startup bare-metal para MCXN947 (Cortex-M33, core 0).
 *
 * - Tabla de vectores: 16 excepciones del núcleo + 156 IRQs del MCXN947.
 * - Reset_Handler: SystemInit() del SDK, copia .data, limpia .bss,
 *   constructores de C y salta a main().
 *
 * Todos los handlers son "weak": para atender una interrupción basta con
 * definir en tu código una función con el mismo nombre, p. ej.
 *     void TSI_END_OF_SCAN_IRQHandler(void) { ... }
 */

#include <stdint.h>
#include "fsl_device_registers.h"

/* Símbolos definidos en el linker script. */
extern uint32_t __etext;        /* inicio de los valores iniciales de .data (en flash) */
extern uint32_t __data_start__;
extern uint32_t __data_end__;
extern uint32_t __bss_start__;
extern uint32_t __bss_end__;
extern uint32_t __StackTop;
extern uint32_t __StackLimit;

extern int main(void);
extern void __libc_init_array(void);

void Reset_Handler(void);
void Default_Handler(void);

/* Excepciones del núcleo. */
void NMI_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SecureFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void)    __attribute__((weak, alias("Default_Handler")));

/* Declaraciones weak de las 156 IRQs y la macro MCXN947_IRQ_VECTORS. */
#include "mcxn947_irq_vectors.h"

typedef void (*vector_t)(void);

/* El nombre __Vectors lo usa SystemInit() para programar SCB->VTOR. */
__attribute__((section(".isr_vector"), used))
const vector_t __Vectors[16 + MCXN947_IRQ_COUNT] = {
	(vector_t)&__StackTop, /* 0: stack pointer inicial */
	Reset_Handler,         /* 1 */
	NMI_Handler,           /* 2 */
	HardFault_Handler,     /* 3 */
	MemManage_Handler,     /* 4 */
	BusFault_Handler,      /* 5 */
	UsageFault_Handler,    /* 6 */
	SecureFault_Handler,   /* 7 */
	0,                     /* 8: reservado (imagen "plain" para la ROM) */
	0,                     /* 9: reservado */
	0,                     /* 10: reservado */
	SVC_Handler,           /* 11 */
	DebugMon_Handler,      /* 12 */
	0,                     /* 13: reservado */
	PendSV_Handler,        /* 14 */
	SysTick_Handler,       /* 15 */
	MCXN947_IRQ_VECTORS
};

__attribute__((noreturn)) void Reset_Handler(void)
{
	__disable_irq();

	/* Límite de stack por hardware (ARMv8-M): un desbordamiento da UsageFault. */
	__set_MSPLIM((uint32_t)&__StackLimit);

	/* FPU, VTOR, caché de flash, ECC de RAM, etc. (SDK de NXP). */
	SystemInit();

	/* .data: copiar valores iniciales de flash a RAM. */
	uint32_t *src = &__etext;
	for (uint32_t *dst = &__data_start__; dst < &__data_end__;) {
		*dst++ = *src++;
	}

	/* .bss: poner a cero. */
	for (uint32_t *dst = &__bss_start__; dst < &__bss_end__;) {
		*dst++ = 0U;
	}

	__libc_init_array();
	__enable_irq();

	(void)main();

	/* main() no debería retornar en bare-metal. */
	for (;;) {
		__WFI();
	}
}

/* Interrupción sin handler propio: se queda aquí para depurar con el debugger. */
void Default_Handler(void)
{
	for (;;) {
		__BKPT(0);
	}
}
