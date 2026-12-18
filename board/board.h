/*
 * FRDM-MCXN947: definiciones de la placa (relojes, LEDs y consola) para el
 * firmware casa_inteligente.
 *
 * Adaptado de la configuración de placa de referencia: se quitan touch, cristal,
 * I2C, ADC y botones porque este proyecto no los usa (REQ-001-08).
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include "fsl_device_registers.h"

/* ---------- Relojes ---------- */

#define BOARD_CORE_CLK_HZ        48000000U   /* FRO_HF */

/* ---------- LED RGB (activo en bajo: 0 = encendido) ---------- */

#define BOARD_LED_RED_GPIO       GPIO0
#define BOARD_LED_RED_PORT       PORT0
#define BOARD_LED_RED_PIN        10U         /* P0_10 */
#define BOARD_LED_GREEN_GPIO     GPIO0
#define BOARD_LED_GREEN_PORT     PORT0
#define BOARD_LED_GREEN_PIN      27U         /* P0_27 */
#define BOARD_LED_BLUE_GPIO      GPIO1
#define BOARD_LED_BLUE_PORT      PORT1
#define BOARD_LED_BLUE_PIN       2U          /* P1_2 */

/* ---------- Consola: LPUART4 = VCOM del MCU-Link ---------- */

#define BOARD_CONSOLE_UART       LPUART4
#define BOARD_CONSOLE_CLK_HZ     12000000U   /* FRO_12M */
#define BOARD_CONSOLE_BAUD       115200U     /* P1_8 = FC4_P0 RXD, P1_9 = FC4_P1 TXD, ALT2 */

/*
 * FRO_12M -> FRO_HF 48 MHz -> MAIN_CLK, AHB/1. Actualiza SystemCoreClock.
 * Si CLOCK_SetupFROHFClocking falla: deja MAIN_CLK = FRO_12M,
 * SystemCoreClock = 12 MHz y devuelve false.
 */
bool BOARD_InitClocks(void);

/*
 * Reloj + reset de PORT0/PORT1; PCR de los 3 LEDs (ALT0, IBE=1) y de
 * P1_8/P1_9 (ALT2, IBE=1). No configura P1_3 (touch).
 */
void BOARD_InitPins(void);

/* FC4: CLOCK_SetClkDiv(kCLOCK_DivFlexcom4Clk, 1) + CLOCK_AttachClk(kFRO12M_to_FLEXCOMM4). */
void BOARD_InitConsoleClock(void);

#endif /* BOARD_H */
