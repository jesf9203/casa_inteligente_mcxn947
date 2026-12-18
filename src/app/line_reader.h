/*
 * Ensamblado de líneas de la consola byte a byte. "\r", "\n" o "\r\n" cuentan
 * como un único fin de línea; las líneas de más de 64 bytes se marcan como
 * demasiado largas sin desbordar el búfer (NFR-001-4). Lógica pura, sin SDK.
 */
#ifndef LINE_READER_H
#define LINE_READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LINE_READER_MAX_LEN 64U   /* S-5 */

typedef enum {
    LINE_NONE = 0,     /* línea aún incompleta */
    LINE_READY,        /* línea completa de <= 64 bytes (puede estar vacía) */
    LINE_TOO_LONG      /* línea completa de > 64 bytes: solo se guardan los primeros 64 */
} line_status_t;

typedef struct {
    char    buf[LINE_READER_MAX_LEN];
    uint8_t len;          /* bytes válidos en buf */
    bool    overflow;     /* llegó más de LINE_READER_MAX_LEN bytes */
    bool    last_was_cr;  /* para tratar "\r\n" como un único fin de línea */
    bool    complete;     /* la línea en buf está terminada: el próximo feed empieza otra */
} line_reader_t;

void line_reader_init(line_reader_t *lr);

/* Procesa un byte recibido.
 *  - '\r': fin de línea.
 *  - '\n': fin de línea, salvo justo después de '\r' (se ignora).
 *  - 0x00: se descarta (no altera last_was_cr: "\r\0\n" es un único fin de línea).
 *  - Otro byte: se añade si cabe; si no, overflow = true (sin desbordar buf).
 * Si devuelve LINE_READY o LINE_TOO_LONG, la línea queda disponible con
 * line_reader_line() hasta la siguiente llamada a line_reader_feed(), que
 * empieza una línea nueva. */
line_status_t line_reader_feed(line_reader_t *lr, uint8_t byte);

/* Pre: la última llamada a feed devolvió LINE_READY o LINE_TOO_LONG.
 * Devuelve el inicio de la línea (sin NUL) y su longitud en *len. */
const char *line_reader_line(const line_reader_t *lr, size_t *len);

#endif /* LINE_READER_H */
