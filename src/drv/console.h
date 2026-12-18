/*
 * Consola en LPUART4 (VCOM del MCU-Link), 115200 8N1, por sondeo y sin
 * bloquear (ADR-01): RX y TX pasan por anillos en RAM y console_service()
 * mueve los datos entre los anillos y las FIFO de hardware en cada vuelta
 * del lazo. No usa interrupciones.
 */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CONSOLE_RX_RING_SIZE   256U
#define CONSOLE_TX_RING_SIZE   512U
#define CONSOLE_TX_SOFT_LIMIT  256U  /* por encima, main deja de procesar líneas (contrapresión) */
#define CONSOLE_LINE_MAX       96U   /* longitud máxima aceptada por console_write_line */

typedef struct {
    uint32_t rx_overrun;   /* veces que se encontró STAT[OR] activo (y se limpió) */
    uint32_t rx_errors;    /* FE/NF/PF limpiados */
    uint32_t rx_dropped;   /* bytes perdidos por anillo RX lleno */
    uint32_t tx_dropped;   /* líneas descartadas por anillo TX lleno */
} console_stats_t;

/* Pre: BOARD_InitPins() ejecutado. Configura el reloj de FC4 (BOARD_InitConsoleClock),
 * LPUART4 115200 8N1, FIFO TX/RX activas (watermarks 0), sin interrupciones.
 * Vacía los anillos y pone las estadísticas a cero.
 * Devuelve false si LPUART_Init no devuelve kStatus_Success. */
bool console_init(void);

/* Llamar en cada vuelta del lazo. No bloquea (como máximo 8 lecturas + 8 escrituras).
 *  1. Mientras haya datos en la FIFO RX: LPUART_ReadByte -> anillo RX (si está lleno, rx_dropped++).
 *  2. Si STAT tiene OR/FE/NF/PF: los limpia (W1C con LPUART_ClearStatusFlags) y cuenta.
 *     Limpiar OR es obligatorio: mientras OR está activo, el LPUART no guarda más datos.
 *  3. Mientras haya datos en el anillo TX y la FIFO TX tenga < 8 bytes: LPUART_WriteByte. */
void console_service(void);

/* Encola text + "\r\n" (todo o nada). text NUL-terminado, strlen(text) <= CONSOLE_LINE_MAX - 2.
 * Devuelve false (y tx_dropped++) si no cabe. No espera ni transmite: lo hace console_service. */
bool console_write_line(const char *text);

bool   console_read_byte(uint8_t *byte);   /* saca un byte del anillo RX; false si vacío */
size_t console_tx_pending(void);           /* bytes en el anillo TX */
void   console_get_stats(console_stats_t *out);

#endif /* CONSOLE_H */
