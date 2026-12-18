/*
 * Normalización de texto para comparar comandos sin mayúsculas ni tildes
 * (REQ-001-10). Lógica pura, sin SDK.
 */
#ifndef TEXT_NORM_H
#define TEXT_NORM_H

#include <stddef.h>

/* Normaliza in situ los len bytes de buf (no necesita NUL ni lo añade).
 *  - 'A'..'Z' -> 'a'..'z'
 *  - UTF-8 C3 A1|81 -> 'a', C3 A9|89 -> 'e', C3 AD|8D -> 'i', C3 B3|93 -> 'o',
 *    C3 BA|9A -> 'u' (2 bytes -> 1 byte)
 *  - Cualquier otro byte (C3 seguido de otra cosa, C3 al final, Latin-1,
 *    0x80..0xFF sueltos) se copia sin cambios.
 * Devuelve la nueva longitud (<= len). Pre: buf != NULL o len == 0. */
size_t text_norm(char *buf, size_t len);

#endif /* TEXT_NORM_H */
