/*
 * Búfer circular de bytes de un productor y un consumidor, sin memoria
 * dinámica: el almacenamiento lo aporta quien lo usa.
 *
 * head y tail son contadores libres de 16 bits que se enmascaran con
 * (size - 1); su diferencia modular es el número de bytes ocupados, así que
 * la capacidad útil es size completo (no se sacrifica una celda).
 */
#ifndef BYTE_RING_H
#define BYTE_RING_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint16_t size;   /* potencia de 2, 2..32768 */
    uint16_t head;   /* índice libre de escritura (contador libre, se enmascara) */
    uint16_t tail;   /* índice libre de lectura */
} byte_ring_t;

/* Pre: storage != NULL, size potencia de 2 en [2, 32768]. Capacidad útil = size. */
void     byte_ring_init(byte_ring_t *r, uint8_t *storage, uint16_t size);
bool     byte_ring_put(byte_ring_t *r, uint8_t b);   /* false si lleno: no sobrescribe */
bool     byte_ring_get(byte_ring_t *r, uint8_t *b);  /* false si vacío */
uint16_t byte_ring_used(const byte_ring_t *r);
uint16_t byte_ring_free(const byte_ring_t *r);

#endif /* BYTE_RING_H */
