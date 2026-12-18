/*
 * LED RGB de la placa (activo en bajo). Nunca hay dos colores encendidos a
 * la vez si se usa leds_show_only (REQ-001-03).
 */
#ifndef LEDS_H
#define LEDS_H

#include <stdbool.h>
#include "app/led_color.h"

void leds_init(void);                        /* GPIO salida, nivel alto = apagado */
void leds_set(led_color_t color, bool on);   /* color < LED_COLOR_COUNT */
void leds_all_off(void);
/* Apaga los otros dos y DESPUÉS enciende color: nunca hay dos encendidos. */
void leds_show_only(led_color_t color);

#endif /* LEDS_H */
