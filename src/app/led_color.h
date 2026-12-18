/*
 * Colores del LED RGB de la placa. Vive en src/app para que la lógica pura
 * (rooms, boot_sequence) no dependa de los drivers; drv/leds.h lo reutiliza.
 */
#ifndef LED_COLOR_H
#define LED_COLOR_H

#include <stdint.h>

typedef enum {
    LED_COLOR_RED = 0,
    LED_COLOR_GREEN,
    LED_COLOR_BLUE,
    LED_COLOR_COUNT
} led_color_t;

#endif /* LED_COLOR_H */
