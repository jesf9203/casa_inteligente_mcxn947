#include "drv/console.h"

#include "board.h"
#include "fsl_lpuart.h"
#include "lib/byte_ring.h"

/* Profundidad de las FIFO del LPUART4 (FSL_FEATURE_LPUART_FIFO_SIZEn = 8). */
#define CONSOLE_HW_FIFO_SIZE  8U

#define CONSOLE_RX_ERROR_FLAGS \
    ((uint32_t)kLPUART_NoiseErrorFlag | (uint32_t)kLPUART_FramingErrorFlag | \
     (uint32_t)kLPUART_ParityErrorFlag)

static uint8_t s_rx_storage[CONSOLE_RX_RING_SIZE];
static uint8_t s_tx_storage[CONSOLE_TX_RING_SIZE];
static byte_ring_t s_rx_ring;
static byte_ring_t s_tx_ring;
static console_stats_t s_stats;

bool console_init(void)
{
    lpuart_config_t cfg;

    byte_ring_init(&s_rx_ring, s_rx_storage, (uint16_t)CONSOLE_RX_RING_SIZE);
    byte_ring_init(&s_tx_ring, s_tx_storage, (uint16_t)CONSOLE_TX_RING_SIZE);
    s_stats = (console_stats_t){ 0 };

    BOARD_InitConsoleClock();

    /* Por defecto: 8N1, sin control de flujo, sin interrupciones. */
    LPUART_GetDefaultConfig(&cfg);
    cfg.baudRate_Bps    = BOARD_CONSOLE_BAUD;
    cfg.txFifoWatermark = 0U;
    cfg.rxFifoWatermark = 0U;
    cfg.enableTx        = true;
    cfg.enableRx        = true;

    /* LPUART_Init también configura LP_FLEXCOMM4 (reloj, reset y modo UART)
     * y activa y vacía las FIFO. No habilita ninguna IRQ. */
    return LPUART_Init(BOARD_CONSOLE_UART, &cfg, BOARD_CONSOLE_CLK_HZ) == kStatus_Success;
}

void console_service(void)
{
    LPUART_Type *const uart = BOARD_CONSOLE_UART;
    uint32_t n;

    /* 1. FIFO RX -> anillo RX (acotado a una FIFO por vuelta). */
    for (n = 0U; (n < CONSOLE_HW_FIFO_SIZE) && (LPUART_GetRxFifoCount(uart) > 0U); n++) {
        const uint8_t b = LPUART_ReadByte(uart);
        if (!byte_ring_put(&s_rx_ring, b)) {
            s_stats.rx_dropped++;
        }
    }

    /* 2. Errores de recepción. Con OR activo el LPUART deja de guardar datos,
     *    así que hay que limpiarlo siempre (W1C) o la consola queda sorda. */
    const uint32_t flags = LPUART_GetStatusFlags(uart);
    const uint32_t to_clear = flags & ((uint32_t)kLPUART_RxOverrunFlag | CONSOLE_RX_ERROR_FLAGS);
    if (to_clear != 0U) {
        if ((flags & (uint32_t)kLPUART_RxOverrunFlag) != 0U) {
            s_stats.rx_overrun++;
        }
        if ((flags & CONSOLE_RX_ERROR_FLAGS) != 0U) {
            s_stats.rx_errors++;
        }
        (void)LPUART_ClearStatusFlags(uart, to_clear);
    }

    /* 3. Anillo TX -> FIFO TX, solo mientras quede hueco: nunca espera. */
    for (n = 0U; n < CONSOLE_HW_FIFO_SIZE; n++) {
        uint8_t b;
        if (LPUART_GetTxFifoCount(uart) >= CONSOLE_HW_FIFO_SIZE) {
            break;
        }
        if (!byte_ring_get(&s_tx_ring, &b)) {
            break;
        }
        LPUART_WriteByte(uart, b);
    }
}

bool console_write_line(const char *text)
{
    size_t len = 0U;

    /* Longitud acotada: no recorre más allá del máximo permitido. */
    while ((len <= (CONSOLE_LINE_MAX - 2U)) && (text[len] != '\0')) {
        len++;
    }

    if ((len > (CONSOLE_LINE_MAX - 2U)) || ((len + 2U) > byte_ring_free(&s_tx_ring))) {
        s_stats.tx_dropped++;
        return false;
    }

    for (size_t i = 0U; i < len; i++) {
        (void)byte_ring_put(&s_tx_ring, (uint8_t)text[i]);
    }
    (void)byte_ring_put(&s_tx_ring, (uint8_t)'\r');
    (void)byte_ring_put(&s_tx_ring, (uint8_t)'\n');
    return true;
}

bool console_read_byte(uint8_t *byte)
{
    return byte_ring_get(&s_rx_ring, byte);
}

size_t console_tx_pending(void)
{
    return (size_t)byte_ring_used(&s_tx_ring);
}

void console_get_stats(console_stats_t *out)
{
    *out = s_stats;
}
