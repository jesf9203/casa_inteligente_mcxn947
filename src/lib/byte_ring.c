#include "byte_ring.h"

void byte_ring_init(byte_ring_t *r, uint8_t *storage, uint16_t size)
{
    r->buf  = storage;
    r->size = size;
    r->head = 0U;
    r->tail = 0U;
}

uint16_t byte_ring_used(const byte_ring_t *r)
{
    /* Resta modular de 16 bits: válida mientras used <= size <= 32768. */
    return (uint16_t)(r->head - r->tail);
}

uint16_t byte_ring_free(const byte_ring_t *r)
{
    return (uint16_t)(r->size - byte_ring_used(r));
}

bool byte_ring_put(byte_ring_t *r, uint8_t b)
{
    if (byte_ring_used(r) >= r->size) {
        return false;
    }
    r->buf[r->head & (uint16_t)(r->size - 1U)] = b;
    /* El índice se publica después de escribir el dato (ver DES: válido
     * también si en el futuro el productor fuera una ISR). */
    r->head = (uint16_t)(r->head + 1U);
    return true;
}

bool byte_ring_get(byte_ring_t *r, uint8_t *b)
{
    if (r->head == r->tail) {
        return false;
    }
    *b = r->buf[r->tail & (uint16_t)(r->size - 1U)];
    r->tail = (uint16_t)(r->tail + 1U);
    return true;
}
