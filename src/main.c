/*
 * casa_inteligente: arranque y superloop.
 *
 * Secuencia: relojes y pines -> LEDs -> SysTick -> secuencia R/G/B ->
 * consola -> banner y "ready" -> superloop sin esperas.
 *
 * El superloop solo hace de pegamento (ADR-04): mueve bytes entre la consola,
 * line_reader, command y house, y traduce las salidas de house (house_io_t) a
 * los drivers de LEDs y consola. Toda la lógica del protocolo vive en src/app.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "app/boot_sequence.h"
#include "app/command.h"
#include "app/house.h"
#include "app/line_reader.h"
#include "app/rooms.h"
#include "board.h"
#include "drv/console.h"
#include "drv/leds.h"
#include "drv/tick.h"
#include "fault.h"
#include "version.h"

/* Bytes de RX que se pasan a line_reader como mucho en una vuelta: una línea
 * máxima más su fin de línea ("\r\n"). Acota la duración de la vuelta aunque
 * el anillo RX esté lleno de basura sin fin de línea (NFR-001-1). */
#define LOOP_RX_BUDGET  (LINE_READER_MAX_LEN + 2U)

/* Diagnóstico para HIL-08: ciclos de la vuelta más larga del superloop
 * (DWT->CYCCNT). Se lee con el depurador; vale 0 si no hay DWT. */
volatile uint32_t g_loop_max_cycles;

static house_t s_house;
static line_reader_t s_line_reader;
static bool s_cyccnt_ok;

/* Secuencia visual de arranque (REQ-001-08). Bloqueante a propósito: ocurre
 * antes de "ready", cuando aún no hay nada que atender (NFR-001-1). */
static void run_boot_sequence(void)
{
    for (uint32_t i = 0U; i < BOOT_STEP_COUNT; i++) {
        leds_show_only(g_boot_sequence[i].color);
        tick_delay_ms(g_boot_sequence[i].on_ms);
    }
    leds_all_off();
}

/* --- Adaptadores house_io_t -> drivers ------------------------------------ */

static void io_show_room(void *ctx, room_t room)
{
    (void)ctx;
    const led_color_t color = room_led(room);

    if (color >= LED_COLOR_COUNT) {
        leds_all_off();
    } else {
        /* Apaga los otros dos antes de encender: nunca hay dos LEDs a la vez
         * y, si es la misma habitación, el LED no parpadea (REQ-001-03). */
        leds_show_only(color);
    }
}

static void io_write_line(void *ctx, const char *text)
{
    (void)ctx;
    /* Con la contrapresión de ADR-08 la línea siempre cabe; si no, el driver
     * la descarta entera y la cuenta en tx_dropped. */
    (void)console_write_line(text);
}

/* --- Medida de la vuelta del lazo (DWT) ------------------------------------ */

static void loop_cycles_init(void)
{
    g_loop_max_cycles = 0U;
    DCB->DEMCR |= DCB_DEMCR_TRCENA_Msk;
    s_cyccnt_ok = ((DWT->CTRL & DWT_CTRL_NOCYCCNT_Msk) == 0U);
    if (s_cyccnt_ok) {
        DWT->CYCCNT = 0U;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
}

static uint32_t loop_cycles_now(void)
{
    return s_cyccnt_ok ? DWT->CYCCNT : 0U;
}

static void loop_cycles_update(uint32_t start)
{
    const uint32_t elapsed = loop_cycles_now() - start;
    if (elapsed > g_loop_max_cycles) {
        g_loop_max_cycles = elapsed;
    }
}

/* --- Superloop -------------------------------------------------------------- */

/* Lee bytes de RX hasta completar como mucho una línea y la aplica a house.
 * Una sola línea por vuelta acota la salida que se encola en cada vuelta. */
static void process_one_line(uint32_t now_ms)
{
    uint8_t byte;

    for (uint32_t n = 0U; (n < LOOP_RX_BUDGET) && console_read_byte(&byte); n++) {
        const line_status_t st = line_reader_feed(&s_line_reader, byte);
        if (st != LINE_NONE) {
            size_t len;
            const char *line = line_reader_line(&s_line_reader, &len);
            command_t cmd;
            command_parse(line, len, st == LINE_TOO_LONG, &cmd);
            house_on_command(&s_house, &cmd, now_ms);
            break;
        }
    }
}

int main(void)
{
    const bool clocks_ok = BOARD_InitClocks();
    BOARD_InitPins();
    leds_init();

    if (!clocks_ok || !tick_init()) {
        fatal_error();
    }

    run_boot_sequence();

    if (!console_init()) {
        fatal_error();
    }
    (void)console_write_line(g_fw_version);
    (void)console_write_line("ready");

    const house_io_t io = {
        .show_room  = io_show_room,
        .write_line = io_write_line,
        .ctx        = NULL,
    };
    house_init(&s_house, &io);
    line_reader_init(&s_line_reader);
    loop_cycles_init();

    for (;;) {
        const uint32_t loop_start = loop_cycles_now();

        console_service();

        const uint32_t now = tick_now_ms();
        house_tick(&s_house, now);

        /* Contrapresión (ADR-08): con la cola TX llena no se procesan líneas
         * nuevas, pero console_service() sigue guardando lo que llega en RX. */
        if (console_tx_pending() <= CONSOLE_TX_SOFT_LIMIT) {
            process_one_line(now);
        }

        loop_cycles_update(loop_start);
    }
}
