/*
 * Parser de comandos de la consola: normaliza la línea (text_norm), la
 * separa en palabras y la clasifica (REQ-001-02, -07, -09, -10, NFR-001-4).
 * No decide qué se responde: eso lo hace house según el estado.
 * Lógica pura, sin SDK.
 */
#ifndef COMMAND_H
#define COMMAND_H

#include <stdbool.h>
#include <stddef.h>
#include "rooms.h"

#define CMD_ARG_MAX 32U   /* bytes que se repiten en los mensajes de error (ver O-1) */

typedef enum {
    CMD_EMPTY = 0,          /* línea vacía o solo espacios/tabs */
    CMD_OCUPADO,            /* "ocupado <hab>" válido: room != ROOM_NONE */
    CMD_FREE,               /* "free" sin argumentos */
    CMD_ERR_OCUPADO_USAGE,  /* "ocupado" con 0 o >= 2 argumentos */
    CMD_ERR_UNKNOWN_ROOM,   /* "ocupado <x>", x no es una habitación: arg = x */
    CMD_ERR_FREE_USAGE,     /* "free" con argumentos */
    CMD_ERR_UNKNOWN_CMD     /* primera palabra desconocida o línea > 64 B: arg = 1.ª palabra */
} cmd_kind_t;

typedef struct {
    cmd_kind_t kind;
    room_t     room;                 /* válido solo si kind == CMD_OCUPADO */
    char       arg[CMD_ARG_MAX + 1]; /* NUL-terminado, normalizado, truncado a CMD_ARG_MAX;
                                        "" si el kind no lleva argumento */
} command_t;

/* Clasifica una línea completa.
 *  line/len: bytes de line_reader_line() (se copian; line no se modifica).
 *  too_long: true si line_reader devolvió LINE_TOO_LONG.
 * Algoritmo:
 *  1. Copia a un búfer local de 64 B y aplica text_norm().
 *  2. Separa en palabras por ' ' y '\t' (cualquier cantidad, delante, entre y detrás).
 *  3. 0 palabras -> CMD_EMPTY (también si too_long).
 *  4. too_long -> CMD_ERR_UNKNOWN_CMD con arg = 1.ª palabra (NFR-001-4).
 *  5. 1.ª == "ocupado": 2 palabras -> room_from_word(2.ª): CMD_OCUPADO o
 *     CMD_ERR_UNKNOWN_ROOM (arg = 2.ª); otro número -> CMD_ERR_OCUPADO_USAGE.
 *  6. 1.ª == "free": 1 palabra -> CMD_FREE; si no -> CMD_ERR_FREE_USAGE.
 *  7. Otro caso -> CMD_ERR_UNKNOWN_CMD con arg = 1.ª palabra.
 * Post: out siempre queda completamente inicializado. No falla. */
void command_parse(const char *line, size_t len, bool too_long, command_t *out);

#endif /* COMMAND_H */
