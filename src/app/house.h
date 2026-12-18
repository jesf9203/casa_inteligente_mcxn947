/*
 * Máquina de estados de la casa: ocupación (una habitación a la vez), ventana
 * de HOUSE_WINDOW_TICKS x HOUSE_TICK_MS con "cuenta N" por plazos absolutos
 * (ADR-02), bloqueo de comandos durante la ventana y liberación con "free".
 * Produce todos los textos del protocolo. La E/S va por callbacks y el tiempo
 * se inyecta (ADR-04): lógica pura, sin SDK.
 */
#ifndef HOUSE_H
#define HOUSE_H

#include <stdbool.h>
#include <stdint.h>
#include "command.h"
#include "rooms.h"

#ifndef HOUSE_TICK_MS
#define HOUSE_TICK_MS       1000U   /* 100 en casa_inteligente_fast */
#endif
#ifndef HOUSE_WINDOW_TICKS
#define HOUSE_WINDOW_TICKS  30U
#endif
#define HOUSE_LINE_MAX      64U     /* longitud máxima de un texto emitido (sin CRLF) */

typedef struct {
    /* Muestra la habitación: ROOM_NONE = los tres LEDs apagados; si no, solo el
     * LED de room_led(room) encendido. Puede llamarse con la habitación actual
     * (no debe parpadear). */
    void (*show_room)(void *ctx, room_t room);
    /* Emite una línea de texto NUL-terminada, <= HOUSE_LINE_MAX, sin "\r\n". */
    void (*write_line)(void *ctx, const char *text);
    void *ctx;
} house_io_t;

typedef enum {
    HOUSE_IDLE = 0,   /* reposo: acepta comandos (room puede ser ROOM_NONE o no) */
    HOUSE_WINDOW      /* ventana de 30 s activa: room != ROOM_NONE */
} house_state_t;

typedef struct {
    house_state_t state;
    room_t        room;
    uint32_t      window_start_ms;
    uint8_t       count;            /* líneas "cuenta" ya emitidas en la ventana */
    house_io_t    io;
} house_t;

/* Estado inicial: HOUSE_IDLE, ROOM_NONE. No llama a io. Pre: io con punteros no nulos. */
void house_init(house_t *h, const house_io_t *io);

/* Avanza el tiempo. En HOUSE_WINDOW emite "cuenta k" por cada k pendiente
 * (k = count+1 .. mientras (uint32_t)(now_ms - window_start_ms) >= k*HOUSE_TICK_MS),
 * en orden y sin saltos; al emitir "cuenta HOUSE_WINDOW_TICKS" emite "listo" a
 * continuación y pasa a HOUSE_IDLE sin tocar el LED (REQ-001-06).
 * Sin efecto en HOUSE_IDLE. Aritmética modular: soporta el desborde de now_ms. */
void house_tick(house_t *h, uint32_t now_ms);

/* Aplica un comando. Primero llama a house_tick(h, now_ms), de modo que un comando
 * que llega en el mismo instante en que vence la ventana ve "listo" antes.
 * Después, según la tabla de la sección "Máquinas de estados". */
void house_on_command(house_t *h, const command_t *cmd, uint32_t now_ms);

house_state_t house_state(const house_t *h);
room_t        house_room(const house_t *h);
uint8_t       house_count(const house_t *h);

#endif /* HOUSE_H */
