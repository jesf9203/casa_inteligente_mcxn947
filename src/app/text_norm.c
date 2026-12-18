#include "text_norm.h"

#include <stdint.h>

#define UTF8_LEAD_C3  0xC3U

/* Segundo byte de una vocal con tilde aguda tras C3 -> vocal ASCII; 0 si no
 * es una de las 10 secuencias admitidas (REQ-001-10). */
static char accent_to_ascii(uint8_t b)
{
    switch (b) {
    case 0xA1U: case 0x81U: return 'a';
    case 0xA9U: case 0x89U: return 'e';
    case 0xADU: case 0x8DU: return 'i';
    case 0xB3U: case 0x93U: return 'o';
    case 0xBAU: case 0x9AU: return 'u';
    default:                return '\0';
    }
}

size_t text_norm(char *buf, size_t len)
{
    size_t w = 0U;   /* escritura: siempre <= r, así que in situ es seguro */
    size_t r = 0U;

    while (r < len) {
        const uint8_t b = (uint8_t)buf[r];

        if ((b == UTF8_LEAD_C3) && ((r + 1U) < len)) {
            const char vowel = accent_to_ascii((uint8_t)buf[r + 1U]);
            if (vowel != '\0') {
                buf[w++] = vowel;
                r += 2U;
                continue;
            }
        }

        if ((b >= (uint8_t)'A') && (b <= (uint8_t)'Z')) {
            buf[w++] = (char)(b + (uint8_t)('a' - 'A'));
        } else {
            buf[w++] = (char)b;
        }
        r++;
    }
    return w;
}
