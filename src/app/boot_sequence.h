/*
 * Secuencia visual de arranque (REQ-001-08): rojo -> verde -> azul, cada
 * color en solitario durante BOOT_STEP_ON_MS. Es una tabla pura para poder
 * probarla en el PC; main.c la recorre con leds_show_only() y tick_delay_ms().
 */
#ifndef BOOT_SEQUENCE_H
#define BOOT_SEQUENCE_H

#include <stdint.h>
#include "led_color.h"

#define BOOT_STEP_COUNT  3U
#define BOOT_STEP_ON_MS  250U          /* S-4: 150..500 ms */

typedef struct {
    led_color_t color;
    uint16_t    on_ms;
} boot_step_t;

/* {RED,250}, {GREEN,250}, {BLUE,250}. main enciende cada color en solitario
 * (leds_show_only) durante on_ms y al final apaga todos. */
extern const boot_step_t g_boot_sequence[BOOT_STEP_COUNT];

#endif /* BOOT_SEQUENCE_H */
