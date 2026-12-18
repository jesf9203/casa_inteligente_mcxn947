/*
 * FRDM-MCXN947: relojes y pines del firmware casa_inteligente.
 *
 * Relojes:
 *   - MAIN_CLK = FRO_HF a 48 MHz (no requiere subir el voltaje del núcleo
 *     ni cambiar los wait-states de la flash).
 *   - El cristal de 24 MHz no se usa (ADR-09): en la referencia solo
 *     alimentaba al touch, que este proyecto no inicializa (REQ-001-08).
 *   - FC4 (consola) funciona con FRO_12M / 1.
 */

#include "board.h"
#include "fsl_clock.h"
#include "fsl_reset.h"

#define BOARD_FRO_12M_HZ   12000000U

/* PCR para un pin GPIO digital (ALT0, buffer de entrada habilitado). */
#define PCR_GPIO   (PORT_PCR_MUX(0U) | PORT_PCR_IBE(1U))
/* PCR de una señal digital de periférico (FLEXCOMM): ALT2 + buffer de entrada. */
#define PCR_ALT2   (PORT_PCR_MUX(2U) | PORT_PCR_IBE(1U))

#define BOARD_CONSOLE_RX_PIN   8U   /* P1_8 = FC4_P0 */
#define BOARD_CONSOLE_TX_PIN   9U   /* P1_9 = FC4_P1 */

bool BOARD_InitClocks(void)
{
	CLOCK_EnableClock(kCLOCK_Scg);

	/* Pasar a FRO 12M de forma segura antes de reconfigurar FRO_HF. */
	CLOCK_AttachClk(kFRO12M_to_MAIN_CLK);
	CLOCK_SetClkDiv(kCLOCK_DivAhbClk, 1U);

	if (CLOCK_SetupFROHFClocking(BOARD_CORE_CLK_HZ) != kStatus_Success) {
		/* Seguimos con FRO_12M para poder avisar por LED (fatal_error). */
		SystemCoreClock = BOARD_FRO_12M_HZ;
		return false;
	}

	CLOCK_AttachClk(kFRO_HF_to_MAIN_CLK);
	SystemCoreClock = BOARD_CORE_CLK_HZ;
	return true;
}

void BOARD_InitPins(void)
{
	/* En MCXN los PORT salen del reset deshabilitados: reloj + liberar reset
	 * antes de tocar sus registros. (GPIO_PinInit hace lo mismo con los GPIO.) */
	CLOCK_EnableClock(kCLOCK_Port0);
	CLOCK_EnableClock(kCLOCK_Port1);
	RESET_ReleasePeripheralReset(kPORT0_RST_SHIFT_RSTn);
	RESET_ReleasePeripheralReset(kPORT1_RST_SHIFT_RSTn);

	BOARD_LED_RED_PORT->PCR[BOARD_LED_RED_PIN]     = PCR_GPIO;
	BOARD_LED_GREEN_PORT->PCR[BOARD_LED_GREEN_PIN] = PCR_GPIO;
	BOARD_LED_BLUE_PORT->PCR[BOARD_LED_BLUE_PIN]   = PCR_GPIO;

	PORT1->PCR[BOARD_CONSOLE_RX_PIN] = PCR_ALT2;
	PORT1->PCR[BOARD_CONSOLE_TX_PIN] = PCR_ALT2;
}

void BOARD_InitConsoleClock(void)
{
	CLOCK_SetClkDiv(kCLOCK_DivFlexcom4Clk, 1U);
	CLOCK_AttachClk(kFRO12M_to_FLEXCOMM4);
}
