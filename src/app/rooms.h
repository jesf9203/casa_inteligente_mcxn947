/*
 * Habitaciones de la casa: nombre en el protocolo y color del LED que las
 * indica (FEAT-001, mapeo de habitaciones). Lógica pura, sin SDK.
 */
#ifndef ROOMS_H
#define ROOMS_H

#include <stddef.h>
#include "led_color.h"

typedef enum {
    ROOM_NONE = 0,     /* sin ocupación */
    ROOM_COCINA,
    ROOM_SALA,
    ROOM_COMEDOR
} room_t;

/* "cocina" | "sala" | "comedor"; ROOM_NONE -> "". Nunca devuelve NULL. */
const char *room_name(room_t room);

/* Pre: room != ROOM_NONE. cocina -> LED_COLOR_RED, sala -> LED_COLOR_BLUE,
 * comedor -> LED_COLOR_GREEN. Con ROOM_NONE devuelve LED_COLOR_COUNT. */
led_color_t room_led(room_t room);

/* word: palabra YA normalizada (text_norm), sin espacios, len bytes (sin NUL).
 * Comparación exacta byte a byte. Devuelve ROOM_NONE si no coincide. */
room_t room_from_word(const char *word, size_t len);

#endif /* ROOMS_H */
