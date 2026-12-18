/*
 * Unit tests de src/app/house (máquina de estados reposo/ventana, contador,
 * bloqueo y free).
 *
 * Se compila dos veces: test_house (HOUSE_TICK_MS = 1000, el .elf real) y
 * test_house_tick100 (-DHOUSE_TICK_MS=100U, el .elf "fast" de Renode). Todos
 * los tiempos se expresan como múltiplos de HOUSE_TICK_MS (TICK).
 *
 * La E/S se observa con un espía de house_io_t que registra, en orden, cada
 * show_room (LED) y cada write_line (texto). Así se comprueba el texto
 * exacto, el orden LED -> texto y que no haya llamadas de más.
 *
 * Los comandos se construyen con command_parse (como hace main), salvo los
 * casos que necesitan un command_t a medida (argumentos de 32 bytes).
 *
 * Requisitos: FEAT-001 REQ-001-02..07, -09, -10, NFR-001-2, NFR-001-4;
 * DES-001 tabla de "Máquinas de estados" y textos exactos.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "app/command.h"
#include "app/house.h"
#include "app/rooms.h"
#include "unity.h"

#ifndef EXPECTED_TICK_MS
#define EXPECTED_TICK_MS 1000U
#endif

#define TICK   ((uint32_t)HOUSE_TICK_MS)
#define WIN    30U                      /* FEAT-001: 30 líneas "cuenta" */
#define T0     ((uint32_t)7777U)        /* instante arbitrario != 0 */

#define TXT_BLOCK      "Error bloque inminente"
#define TXT_FREED      "Liberado"
#define TXT_NO_OCC     "err sin ocupacion"
#define TXT_LISTO      "listo"
#define TXT_USE_OCUP   "err uso: ocupado <cocina|sala|comedor>"
#define TXT_USE_FREE   "err uso: free"

/* ---------------- espía de house_io_t ---------------- */

typedef enum { EV_SHOW, EV_LINE } ev_type_t;

typedef struct {
    ev_type_t type;
    room_t    room;                       /* EV_SHOW */
    char      text[HOUSE_LINE_MAX + 1U];  /* EV_LINE */
} ev_t;

#define MAX_EV 1024U

static ev_t     s_ev[MAX_EV];
static unsigned s_nev;
static bool     s_ev_overflow;
static bool     s_text_too_long;
static bool     s_bad_ctx;
static int      s_ctx_tag;
static house_t  s_house;

static void spy_show_room(void *ctx, room_t room)
{
    if (ctx != &s_ctx_tag) {
        s_bad_ctx = true;
    }
    if (s_nev >= MAX_EV) {
        s_ev_overflow = true;
        return;
    }
    s_ev[s_nev].type = EV_SHOW;
    s_ev[s_nev].room = room;
    s_ev[s_nev].text[0] = '\0';
    s_nev++;
}

static void spy_write_line(void *ctx, const char *text)
{
    if (ctx != &s_ctx_tag) {
        s_bad_ctx = true;
    }
    /* Longitud acotada: no se lee más allá de HOUSE_LINE_MAX + 1 bytes. */
    size_t n = 0U;
    while (n <= HOUSE_LINE_MAX && text[n] != '\0') {
        n++;
    }
    if (n > HOUSE_LINE_MAX) {
        s_text_too_long = true;
        n = HOUSE_LINE_MAX;
    }
    if (s_nev >= MAX_EV) {
        s_ev_overflow = true;
        return;
    }
    s_ev[s_nev].type = EV_LINE;
    s_ev[s_nev].room = ROOM_NONE;
    memcpy(s_ev[s_nev].text, text, n);
    s_ev[s_nev].text[n] = '\0';
    s_nev++;
}

static const house_io_t s_io = { spy_show_room, spy_write_line, &s_ctx_tag };

void setUp(void)
{
    memset(s_ev, 0, sizeof s_ev);
    s_nev = 0U;
    s_ev_overflow = false;
    s_text_too_long = false;
    s_bad_ctx = false;
    memset(&s_house, 0xA5, sizeof s_house);   /* house_init debe inicializarlo todo */
    house_init(&s_house, &s_io);
}

void tearDown(void)
{
    TEST_ASSERT_FALSE_MESSAGE(s_text_too_long,
        "NFR-001-4: house emitió un texto de más de HOUSE_LINE_MAX (64) bytes");
    TEST_ASSERT_FALSE_MESSAGE(s_bad_ctx, "house_io_t: ctx no se pasó tal cual a los callbacks");
    TEST_ASSERT_FALSE_MESSAGE(s_ev_overflow, "espía: demasiados eventos (bucle de emisión?)");
}

/* ---------------- ayudantes ---------------- */

static void cmd_line(const char *line, uint32_t now)
{
    command_t c;
    command_parse(line, strlen(line), false, &c);
    house_on_command(&s_house, &c, now);
}

/* Línea de más de 64 B (LINE_TOO_LONG): llegan sus primeros 64 bytes, que son
 * prefix seguido de pad hasta completar 64. */
static void cmd_too_long(const char *prefix, char pad, uint32_t now)
{
    char buf[64];
    size_t n = strlen(prefix);
    memset(buf, pad, sizeof buf);
    memcpy(buf, prefix, n < sizeof buf ? n : sizeof buf);
    command_t c;
    command_parse(buf, sizeof buf, true, &c);
    house_on_command(&s_house, &c, now);
}

static void tick(uint32_t now)
{
    house_tick(&s_house, now);
}

static unsigned mark(void)
{
    return s_nev;
}

static const char *cuenta(unsigned k)
{
    static char buf[16];
    (void)snprintf(buf, sizeof buf, "cuenta %u", k);
    return buf;
}

static unsigned shows_since(unsigned m)
{
    unsigned n = 0U;
    for (unsigned i = m; i < s_nev; i++) {
        if (s_ev[i].type == EV_SHOW) {
            n++;
        }
    }
    return n;
}

static unsigned lines_since(unsigned m)
{
    unsigned n = 0U;
    for (unsigned i = m; i < s_nev; i++) {
        if (s_ev[i].type == EV_LINE) {
            n++;
        }
    }
    return n;
}

/* i-ésima línea de texto emitida desde m (0 = la primera). */
static const char *line_at(unsigned m, unsigned i)
{
    for (unsigned j = m; j < s_nev; j++) {
        if (s_ev[j].type == EV_LINE) {
            if (i == 0U) {
                return s_ev[j].text;
            }
            i--;
        }
    }
    return "<no hay línea>";
}

/* Las líneas emitidas desde m son exactamente exp[0..n). */
static void expect_lines(unsigned m, const char *const *exp, unsigned n, const char *msg)
{
    char full[200];
    for (unsigned i = 0U; i < n; i++) {
        (void)snprintf(full, sizeof full, "%s [línea %u]", msg, i);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(exp[i], line_at(m, i), full);
    }
    (void)snprintf(full, sizeof full, "%s [número de líneas]", msg);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(n, lines_since(m), full);
}

static void expect_one_line(unsigned m, const char *exp, const char *msg)
{
    const char *const v[] = { exp };
    expect_lines(m, v, 1U, msg);
}

static void expect_nothing(unsigned m, const char *msg)
{
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0U, s_nev - m, msg);
}

static void expect_no_show(unsigned m, const char *msg)
{
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0U, shows_since(m), msg);
}

/* Desde m: exactamente un show_room(room) y es el PRIMER evento (LED antes
 * que el texto, DES-001 "Máquinas de estados"). */
static void expect_show_first(unsigned m, room_t room, const char *msg)
{
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1U, shows_since(m), msg);
    TEST_ASSERT_TRUE_MESSAGE(s_nev > m, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(EV_SHOW, s_ev[m].type, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(room, s_ev[m].room, msg);
}

static void expect_state(house_state_t st, room_t room, const char *msg)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(st, house_state(&s_house), msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(room, house_room(&s_house), msg);
}

/* Abre una ventana con "ocupado <room>" en t y comprueba la aceptación. */
static void open_window(const char *room_word, room_t room, uint32_t t)
{
    char line[32];
    char ok[32];
    (void)snprintf(line, sizeof line, "ocupado %s", room_word);
    (void)snprintf(ok, sizeof ok, "ok %s", room_word);
    unsigned m = mark();
    cmd_line(line, t);
    expect_one_line(m, ok, "REQ-001-02: respuesta a ocupado");
    expect_state(HOUSE_WINDOW, room, "REQ-001-04: ocupado debe abrir la ventana");
}

/* Recorre una ventana abierta en t0 hasta "listo", tick a tick en los plazos
 * exactos, comprobando k*TICK-1 (nada) y k*TICK ("cuenta k"). */
static void run_window_exact(uint32_t t0)
{
    for (unsigned k = 1U; k <= WIN; k++) {
        unsigned m = mark();
        tick(t0 + k * TICK - 1U);
        expect_nothing(m, "REQ-001-04: nada debe salir 1 ms antes del plazo k*TICK");
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(k - 1U, house_count(&s_house), "REQ-001-04: house_count");
        tick(t0 + k * TICK);
        if (k < WIN) {
            expect_one_line(m, cuenta(k), "REQ-001-04: 'cuenta k' exactamente en k*TICK");
            TEST_ASSERT_EQUAL_INT_MESSAGE(HOUSE_WINDOW, house_state(&s_house),
                "REQ-001-04: la ventana sigue abierta antes de cuenta 30");
        } else {
            const char *const v[] = { "cuenta 30", TXT_LISTO };
            expect_lines(m, v, 2U, "REQ-001-04: 'cuenta 30' y 'listo' seguidas");
        }
        expect_no_show(m, "REQ-001-04/-06: la cuenta no toca el LED");
    }
}

/* ================= sanity de la compilación ================= */

static void test_REQ_001_04_tick_constant_matches_build_variant(void)
{
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(EXPECTED_TICK_MS, HOUSE_TICK_MS,
        "REQ-001-04: HOUSE_TICK_MS no coincide con la variante de test compilada");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(WIN, HOUSE_WINDOW_TICKS,
        "REQ-001-04: la ventana debe ser de 30 líneas 'cuenta'");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(64U, HOUSE_LINE_MAX, "DES-001: HOUSE_LINE_MAX = 64");
}

static void test_REQ_001_02_init_is_idle_without_io(void)
{
    expect_state(HOUSE_IDLE, ROOM_NONE, "house_init: reposo y sin ocupación");
    TEST_ASSERT_EQUAL_UINT8(0U, house_count(&s_house));
    expect_nothing(0U, "house_init no debe llamar a io");
    tick(T0);
    tick(T0 + 100U * TICK);
    expect_nothing(0U, "house_tick en reposo no tiene efecto");
}

/* ================= REQ-001-02 ocupado ================= */

static void test_REQ_001_02_ocupado_cocina_ok_and_window(void)
{
    unsigned m = mark();
    cmd_line("ocupado cocina", T0);
    expect_show_first(m, ROOM_COCINA, "REQ-001-02/-03: LED de cocina antes de 'ok cocina'");
    expect_one_line(m, "ok cocina", "REQ-001-02: 'ocupado cocina' -> 'ok cocina'");
    expect_state(HOUSE_WINDOW, ROOM_COCINA, "REQ-001-02: inicia la ventana");
    TEST_ASSERT_EQUAL_UINT8(0U, house_count(&s_house));
    m = mark();
    tick(T0 + TICK);
    expect_one_line(m, "cuenta 1", "REQ-001-04: la ventana empieza en el instante del comando");
}

static void test_REQ_001_02_ocupado_sala_with_spaces(void)
{
    unsigned m = mark();
    cmd_line("OCUPADO   Sala  ", T0);
    expect_show_first(m, ROOM_SALA, "REQ-001-02: LED de sala");
    expect_one_line(m, "ok sala", "REQ-001-02: 'OCUPADO   Sala  ' -> 'ok sala'");
    expect_state(HOUSE_WINDOW, ROOM_SALA, "REQ-001-02: ventana de sala");
}

static void test_REQ_001_02_ocupado_comedor_mixed_case(void)
{
    unsigned m = mark();
    cmd_line("Ocupado COMEDOR", T0);
    expect_show_first(m, ROOM_COMEDOR, "REQ-001-02: LED de comedor");
    expect_one_line(m, "ok comedor", "REQ-001-02: 'Ocupado COMEDOR' -> 'ok comedor'");
    expect_state(HOUSE_WINDOW, ROOM_COMEDOR, "REQ-001-02: ventana de comedor");
}

static void test_REQ_001_02_ocupado_without_room_usage_error(void)
{
    unsigned m = mark();
    cmd_line("ocupado", T0);
    expect_one_line(m, TXT_USE_OCUP, "REQ-001-02: 'ocupado' sin habitación");
    expect_no_show(m, "REQ-001-02: el error de uso no cambia ningún LED");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-02: el error de uso no inicia la ventana");
    m = mark();
    tick(T0 + 5U * TICK);
    expect_nothing(m, "REQ-001-02: sin ventana no hay 'cuenta'");
}

static void test_REQ_001_02_ocupado_two_args_usage_error(void)
{
    unsigned m = mark();
    cmd_line("ocupado sala cocina", T0);
    expect_one_line(m, TXT_USE_OCUP, "REQ-001-02: 'ocupado' con 2 argumentos");
    expect_no_show(m, "REQ-001-02: no cambia ningún LED");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-02: no inicia la ventana");
}

static void test_REQ_001_02_ocupado_garaje_unknown_room(void)
{
    unsigned m = mark();
    cmd_line("ocupado garaje", T0);
    expect_one_line(m, "err habitacion desconocida: garaje", "REQ-001-02: 'ocupado garaje'");
    expect_no_show(m, "REQ-001-02: habitación desconocida no cambia ningún LED");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-02: habitación desconocida no inicia la ventana");
    m = mark();
    tick(T0 + 5U * TICK);
    expect_nothing(m, "REQ-001-02: sin ventana no hay 'cuenta'");
}

static void test_REQ_001_02_errors_keep_previous_occupation(void)
{
    /* Reposo con sala ocupada: los errores no tocan ni el LED ni la ocupación. */
    open_window("sala", ROOM_SALA, T0);
    tick(T0 + WIN * TICK);
    expect_state(HOUSE_IDLE, ROOM_SALA, "precondición: reposo con sala");
    unsigned m = mark();
    cmd_line("ocupado garaje", T0 + 40U * TICK);
    cmd_line("ocupado", T0 + 40U * TICK);
    cmd_line("ocupado sala cocina", T0 + 40U * TICK);
    const char *const v[] = { "err habitacion desconocida: garaje", TXT_USE_OCUP, TXT_USE_OCUP };
    expect_lines(m, v, 3U, "REQ-001-02: errores con sala ocupada");
    expect_no_show(m, "REQ-001-02: los errores no cambian el LED");
    expect_state(HOUSE_IDLE, ROOM_SALA, "REQ-001-02: los errores no cambian la ocupación");
}

static void test_REQ_001_02_empty_line_in_idle_no_effect(void)
{
    unsigned m = mark();
    cmd_line("", T0);
    cmd_line("   \t ", T0);
    expect_nothing(m, "REQ-001-07: línea vacía o en blanco en reposo: sin respuesta");
    expect_state(HOUSE_IDLE, ROOM_NONE, "línea vacía no cambia el estado");
}

/* ================= REQ-001-03 LED, una a la vez ================= */

static void test_REQ_001_03_change_room_after_window(void)
{
    open_window("sala", ROOM_SALA, T0);
    tick(T0 + WIN * TICK);
    expect_state(HOUSE_IDLE, ROOM_SALA, "precondición: sala fuera de la ventana");
    uint32_t t1 = T0 + WIN * TICK + 3U * TICK;
    unsigned m = mark();
    cmd_line("ocupado comedor", t1);
    /* Un único show_room(COMEDOR): el adaptador apaga el azul y enciende el
     * verde sin pasar por dos encendidos. Nada de show_room(NONE) intermedio. */
    expect_show_first(m, ROOM_COMEDOR, "REQ-001-03: sala -> comedor con una sola llamada");
    expect_one_line(m, "ok comedor", "REQ-001-03: 'ok comedor'");
    expect_state(HOUSE_WINDOW, ROOM_COMEDOR, "REQ-001-03: nueva ventana de comedor");
}

static void test_REQ_001_03_same_room_again_restarts_window(void)
{
    open_window("comedor", ROOM_COMEDOR, T0);
    tick(T0 + WIN * TICK);
    uint32_t t1 = T0 + WIN * TICK + TICK / 2U + 7U;  /* fuera de fase con la ventana anterior */
    unsigned m = mark();
    cmd_line("ocupado comedor", t1);
    for (unsigned i = m; i < s_nev; i++) {
        if (s_ev[i].type == EV_SHOW) {
            TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_COMEDOR, s_ev[i].room,
                "REQ-001-03: re-ocupar comedor no debe apagar el verde (sin parpadeo)");
        }
    }
    expect_one_line(m, "ok comedor", "REQ-001-03: re-ocupar comedor -> 'ok comedor'");
    expect_state(HOUSE_WINDOW, ROOM_COMEDOR, "REQ-001-03: se inicia una nueva ventana");
    TEST_ASSERT_EQUAL_UINT8(0U, house_count(&s_house));
    /* La nueva ventana cuenta desde t1: nada en t1+TICK-1, 'cuenta 1' en t1+TICK, ... */
    run_window_exact(t1);
}

static void test_REQ_001_03_each_room_shows_its_own(void)
{
    static const struct { const char *w; room_t r; } rooms[] = {
        { "cocina", ROOM_COCINA }, { "sala", ROOM_SALA }, { "comedor", ROOM_COMEDOR },
        { "cocina", ROOM_COCINA },
    };
    uint32_t t = T0;
    for (unsigned i = 0U; i < 4U; i++) {
        unsigned m = mark();
        char line[24];
        (void)snprintf(line, sizeof line, "ocupado %s", rooms[i].w);
        cmd_line(line, t);
        expect_show_first(m, rooms[i].r, "REQ-001-03: show_room con la habitación aceptada");
        expect_state(HOUSE_WINDOW, rooms[i].r, "REQ-001-03: una sola habitación ocupada");
        t += WIN * TICK;
        tick(t);
        t += TICK;
    }
}

/* ================= REQ-001-04 contador ================= */

static void test_REQ_001_04_cuenta_exactly_at_each_deadline(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    run_window_exact(T0);
    expect_state(HOUSE_IDLE, ROOM_COCINA, "REQ-001-04: tras 'listo' la ventana termina");
    unsigned m = mark();
    tick(T0 + 1000U * TICK);
    expect_nothing(m, "REQ-001-04: tras 'listo' no sale nada más");
}

static void test_REQ_001_04_full_sequence_exact_texts(void)
{
    open_window("sala", ROOM_SALA, T0);
    unsigned m = mark();
    for (uint32_t t = T0; t <= T0 + WIN * TICK + 5U * TICK; t += TICK / 10U) {
        tick(t);
    }
    static const char *const v[] = {
        "cuenta 1", "cuenta 2", "cuenta 3", "cuenta 4", "cuenta 5", "cuenta 6",
        "cuenta 7", "cuenta 8", "cuenta 9", "cuenta 10", "cuenta 11", "cuenta 12",
        "cuenta 13", "cuenta 14", "cuenta 15", "cuenta 16", "cuenta 17", "cuenta 18",
        "cuenta 19", "cuenta 20", "cuenta 21", "cuenta 22", "cuenta 23", "cuenta 24",
        "cuenta 25", "cuenta 26", "cuenta 27", "cuenta 28", "cuenta 29", "cuenta 30",
        "listo",
    };
    expect_lines(m, v, 31U, "REQ-001-04: 30 'cuenta N' sin ceros a la izquierda y 'listo'");
}

static void test_REQ_001_04_all_deadlines_in_one_call(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    unsigned m = mark();
    tick(T0 + WIN * TICK);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(31U, lines_since(m),
        "REQ-001-04: 30 plazos vencidos en una llamada -> 30 'cuenta' + 'listo'");
    for (unsigned k = 1U; k <= WIN; k++) {
        TEST_ASSERT_EQUAL_STRING_MESSAGE(cuenta(k), line_at(m, k - 1U),
            "REQ-001-04: en orden y sin saltos");
    }
    TEST_ASSERT_EQUAL_STRING_MESSAGE(TXT_LISTO, line_at(m, WIN), "REQ-001-04: 'listo' al final");
    expect_no_show(m, "REQ-001-06: 'listo' no toca el LED");
    expect_state(HOUSE_IDLE, ROOM_COCINA, "REQ-001-04: reposo con cocina tras 'listo'");
}

static void test_REQ_001_04_much_later_call_still_stops_at_30(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    unsigned m = mark();
    tick(T0 + 500U * TICK);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(31U, lines_since(m),
        "REQ-001-04: nunca más de 30 'cuenta' aunque venzan más plazos");
    TEST_ASSERT_EQUAL_STRING(TXT_LISTO, line_at(m, 30U));
}

static void test_REQ_001_04_cuenta30_and_listo_same_call(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 29U * TICK);
    unsigned m = mark();
    tick(T0 + 30U * TICK);
    const char *const v[] = { "cuenta 30", TXT_LISTO };
    expect_lines(m, v, 2U, "REQ-001-04: 'listo' inmediatamente después de 'cuenta 30'");
    expect_no_show(m, "REQ-001-06: sin show_room al terminar");
}

static void test_REQ_001_04_several_overdue_deadlines_recovered(void)
{
    open_window("sala", ROOM_SALA, T0);
    unsigned m = mark();
    tick(T0 + 5U * TICK + TICK / 2U);
    const char *const v[] = { "cuenta 1", "cuenta 2", "cuenta 3", "cuenta 4", "cuenta 5" };
    expect_lines(m, v, 5U, "REQ-001-04: plazos vencidos se emiten todos, en orden");
    TEST_ASSERT_EQUAL_UINT8(5U, house_count(&s_house));
    m = mark();
    tick(T0 + 6U * TICK - 1U);
    expect_nothing(m, "REQ-001-04: el siguiente plazo sigue siendo 6*TICK");
    tick(T0 + 6U * TICK);
    expect_one_line(m, "cuenta 6", "REQ-001-04: 'cuenta 6' en 6*TICK");
}

static void test_REQ_001_04_repeated_tick_same_instant_no_duplicates(void)
{
    open_window("sala", ROOM_SALA, T0);
    unsigned m = mark();
    tick(T0 + 3U * TICK);
    tick(T0 + 3U * TICK);
    tick(T0 + 3U * TICK + 1U);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(3U, lines_since(m), "REQ-001-04: sin líneas duplicadas");
}

static void test_REQ_001_04_rejects_at_29_9_s_accepts_after_listo(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 29U * TICK);
    unsigned m = mark();
    cmd_line("ocupado sala", T0 + 30U * TICK - TICK / 10U);   /* 29,9 s */
    expect_one_line(m, TXT_BLOCK, "REQ-001-04: 'ocupado sala' a 29,9 s se rechaza");
    expect_no_show(m, "REQ-001-05: el rechazo no cambia el LED");
    expect_state(HOUSE_WINDOW, ROOM_COCINA, "REQ-001-05: sigue la ventana de cocina");
    m = mark();
    tick(T0 + 30U * TICK);
    const char *const v[] = { "cuenta 30", TXT_LISTO };
    expect_lines(m, v, 2U, "REQ-001-04: fin de la ventana");
    m = mark();
    cmd_line("ocupado sala", T0 + 30U * TICK + 1U);
    expect_show_first(m, ROOM_SALA, "REQ-001-04: tras 'listo' se acepta");
    expect_one_line(m, "ok sala", "REQ-001-04/-05: 'ok sala' tras 'listo'");
}

static void test_REQ_001_04_command_at_expiry_sees_listo_first(void)
{
    /* El comando llega en el mismo instante en que vence la ventana, sin que
     * house_tick haya corrido antes: debe salir "listo" y luego "ok sala". */
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 29U * TICK);
    unsigned m = mark();
    cmd_line("ocupado sala", T0 + 30U * TICK);
    const char *const v[] = { "cuenta 30", TXT_LISTO, "ok sala" };
    expect_lines(m, v, 3U, "REQ-001-04: comando al vencer la ventana: 'listo' antes de 'ok'");
    expect_state(HOUSE_WINDOW, ROOM_SALA, "REQ-001-04: el comando abre la nueva ventana");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1U, shows_since(m), "REQ-001-03: un solo show_room(sala)");
}

static void test_REQ_001_04_command_one_ms_before_expiry_rejected(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    unsigned m = mark();
    cmd_line("ocupado sala", T0 + 30U * TICK - 1U);
    TEST_ASSERT_EQUAL_UINT32(30U, lines_since(m));
    TEST_ASSERT_EQUAL_STRING_MESSAGE("cuenta 29", line_at(m, 28U), "REQ-001-04: hasta cuenta 29");
    TEST_ASSERT_EQUAL_STRING_MESSAGE(TXT_BLOCK, line_at(m, 29U),
        "REQ-001-05: a 30*TICK-1 la ventana sigue activa");
    expect_state(HOUSE_WINDOW, ROOM_COCINA, "REQ-001-05: sigue cocina");
}

static void test_REQ_001_04_uint32_wraparound_0xFFFFF000(void)
{
    const uint32_t t0 = 0xFFFFF000U;
    open_window("comedor", ROOM_COMEDOR, t0);
    run_window_exact(t0);
    expect_state(HOUSE_IDLE, ROOM_COMEDOR, "REQ-001-04: desborde de uint32 en la ventana");
}

static void test_REQ_001_04_uint32_wraparound_mid_window(void)
{
    /* El contador de ms desborda entre cuenta 14 y cuenta 15 en ambas variantes. */
    const uint32_t t0 = (uint32_t)(0U - 15U * TICK + TICK / 3U);
    open_window("sala", ROOM_SALA, t0);
    run_window_exact(t0);
    expect_state(HOUSE_IDLE, ROOM_SALA, "REQ-001-04: desborde a mitad de ventana");
}

static void test_REQ_001_04_window_start_at_zero(void)
{
    open_window("cocina", ROOM_COCINA, 0U);
    run_window_exact(0U);
}

/* ================= NFR-001-2 sin deriva ================= */

static void test_NFR_001_2_deadlines_are_absolute_no_drift(void)
{
    /* El lazo llega tarde (40 % de TICK) a los plazos impares. Si el contador
     * fuera relativo ("TICK desde la última línea"), el plazo par siguiente se
     * retrasaría también y no saldría en su instante exacto. */
    open_window("cocina", ROOM_COCINA, T0);
    for (unsigned k = 1U; k < WIN - 1U; k += 2U) {
        unsigned m = mark();
        tick(T0 + k * TICK + (TICK * 4U) / 10U);
        expect_one_line(m, cuenta(k), "NFR-001-2: cuenta k con el lazo retrasado");
        m = mark();
        tick(T0 + (k + 1U) * TICK - 1U);
        expect_nothing(m, "NFR-001-2: el plazo k+1 no se adelanta");
        tick(T0 + (k + 1U) * TICK);
        expect_one_line(m, cuenta(k + 1U),
            "NFR-001-2: el plazo k+1 es t0+(k+1)*TICK aunque la línea k saliera tarde");
    }
    unsigned m = mark();
    tick(T0 + WIN * TICK - 1U);
    expect_one_line(m, "cuenta 29", "NFR-001-2: cuenta 29");
    m = mark();
    tick(T0 + WIN * TICK);
    const char *const v[] = { "cuenta 30", TXT_LISTO };
    expect_lines(m, v, 2U, "NFR-001-2: la ventana dura exactamente 30*TICK");
}

static void test_NFR_001_2_block_errors_do_not_shift_cadence(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    for (unsigned k = 1U; k <= 10U; k++) {
        cmd_line("hola", T0 + k * TICK - TICK / 2U);
        cmd_line("ocupado sala", T0 + k * TICK - 1U);
    }
    tick(T0 + 10U * TICK);
    unsigned m = mark();
    tick(T0 + 11U * TICK - 1U);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(10U, house_count(&s_house),
        "REQ-001-05: los errores no alteran la cadencia del contador");
    expect_nothing(m, "REQ-001-05: 'cuenta 11' no se adelanta");
    tick(T0 + 11U * TICK);
    expect_one_line(m, "cuenta 11", "REQ-001-05: 'cuenta 11' en 11*TICK");
}

/* ================= REQ-001-05 bloqueo ================= */

static void test_REQ_001_05_rejects_ocupado_in_window(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 3U * TICK);
    unsigned m = mark();
    cmd_line("ocupado sala", T0 + 3U * TICK + TICK / 2U);
    expect_one_line(m, TXT_BLOCK, "REQ-001-05: 'ocupado sala' en ventana");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(22U, (uint32_t)strlen(line_at(m, 0U)),
        "REQ-001-05: 'Error bloque inminente' tiene 22 caracteres");
    expect_no_show(m, "REQ-001-05: el rojo sigue y el azul sigue apagado");
    expect_state(HOUSE_WINDOW, ROOM_COCINA, "REQ-001-05: estado sin cambios");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(3U, house_count(&s_house), "REQ-001-05: la cuenta no se reinicia");
    m = mark();
    tick(T0 + 4U * TICK);
    expect_one_line(m, "cuenta 4", "REQ-001-05: el contador continúa sin saltarse números");
}

static void test_REQ_001_05_rejects_same_room_in_window(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    unsigned m = mark();
    cmd_line("ocupado cocina", T0 + TICK / 2U);
    expect_one_line(m, TXT_BLOCK, "REQ-001-05: re-ocupar en ventana también se rechaza");
    expect_no_show(m, "REQ-001-05: sin cambio de LED");
    m = mark();
    tick(T0 + TICK);
    expect_one_line(m, "cuenta 1", "REQ-001-05: la ventana no se reinicia");
}

static void test_REQ_001_05_five_commands_five_errors_nothing_queued(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 2U * TICK);
    unsigned m = mark();
    cmd_line("ocupado sala", T0 + 2U * TICK + 1U);
    cmd_line("hola", T0 + 2U * TICK + 2U);
    cmd_line("ocupado", T0 + 2U * TICK + 3U);
    cmd_line("xyz", T0 + 2U * TICK + 4U);
    cmd_line("ocupado comedor", T0 + 2U * TICK + 5U);
    const char *const v[] = { TXT_BLOCK, TXT_BLOCK, TXT_BLOCK, TXT_BLOCK, TXT_BLOCK };
    expect_lines(m, v, 5U, "REQ-001-05: 5 comandos -> 5 'Error bloque inminente'");
    m = mark();
    tick(T0 + WIN * TICK);
    TEST_ASSERT_EQUAL_STRING(TXT_LISTO, line_at(m, lines_since(m) - 1U));
    m = mark();
    tick(T0 + WIN * TICK + 10U * TICK);
    expect_nothing(m, "REQ-001-05: ningún comando rechazado se ejecuta tras 'listo'");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1U, shows_since(0U),
        "REQ-001-05: el único cambio de LED es el de 'ocupado cocina'");
    expect_state(HOUSE_IDLE, ROOM_COCINA, "REQ-001-05: sigue cocina tras 'listo'");
}

static void test_REQ_001_05_every_non_free_kind_rejected(void)
{
    static const char *const lines[] = {
        "ocupado sala", "ocupado", "ocupado a b", "ocupado garaje", "free cocina",
        "led r 1", "FREEE", "ping",
    };
    open_window("comedor", ROOM_COMEDOR, T0);
    for (unsigned i = 0U; i < sizeof lines / sizeof lines[0]; i++) {
        unsigned m = mark();
        cmd_line(lines[i], T0 + 1U + i);
        expect_one_line(m, TXT_BLOCK, lines[i]);
        expect_no_show(m, "REQ-001-05: en ventana nada cambia el LED salvo free");
    }
    expect_state(HOUSE_WINDOW, ROOM_COMEDOR, "REQ-001-05: estado sin cambios");
    TEST_ASSERT_EQUAL_UINT8(0U, house_count(&s_house));
}

static void test_REQ_001_05_blank_line_in_window_no_response(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    unsigned m = mark();
    cmd_line("", T0 + 10U);
    cmd_line("      ", T0 + 11U);
    cmd_line("\t\t", T0 + 12U);
    expect_nothing(m, "REQ-001-05: línea vacía o en blanco en ventana: sin respuesta");
    expect_state(HOUSE_WINDOW, ROOM_COCINA, "REQ-001-05: sin cambios");
}

static void test_REQ_001_05_too_long_line_in_window_blocked(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    unsigned m = mark();
    /* Primeros 64 bytes de una línea de 100: "free" + espacios (O-1). */
    cmd_too_long("free", ' ', T0 + 5U);
    expect_one_line(m, TXT_BLOCK, "NFR-001-4: línea > 64 B en ventana -> 'Error bloque inminente'");
    expect_no_show(m, "NFR-001-4: la línea larga no libera ni cambia el LED");
    expect_state(HOUSE_WINDOW, ROOM_COCINA, "NFR-001-4: la ventana sigue");
    m = mark();
    cmd_too_long("ocupado sala ", 'a', T0 + 6U);
    expect_one_line(m, TXT_BLOCK, "NFR-001-4: 'ocupado sala...' > 64 B en ventana");
}

static void test_REQ_001_05_too_long_blank_line_in_window_no_response(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    unsigned m = mark();
    cmd_too_long("", ' ', T0 + 5U);
    expect_nothing(m, "O-1: línea larga solo con blancos -> sin respuesta");
}

static void test_REQ_001_05_accepts_after_listo(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + WIN * TICK);
    unsigned m = mark();
    cmd_line("ocupado sala", T0 + WIN * TICK + 10U);
    expect_show_first(m, ROOM_SALA, "REQ-001-05: tras 'listo' se acepta");
    expect_one_line(m, "ok sala", "REQ-001-05: 'ok sala' tras 'listo'");
}

/* ================= REQ-001-06 LED tras la ventana ================= */

static void test_REQ_001_06_led_kept_after_listo(void)
{
    unsigned m0 = mark();
    open_window("sala", ROOM_SALA, T0);
    unsigned m = mark();
    tick(T0 + WIN * TICK);
    for (unsigned s = 1U; s <= 5U; s++) {
        tick(T0 + WIN * TICK + s * TICK);
    }
    expect_no_show(m, "REQ-001-06: ningún show_room al emitir 'listo' ni en los 5 s siguientes");
    TEST_ASSERT_EQUAL_UINT32(1U, shows_since(m0));
    expect_state(HOUSE_IDLE, ROOM_SALA, "REQ-001-06: sala sigue ocupada tras 'listo'");
}

/* ================= REQ-001-07 comandos desconocidos ================= */

static void test_REQ_001_07_led_r_1_unknown(void)
{
    unsigned m = mark();
    cmd_line("led r 1", T0);
    expect_one_line(m, "err comando desconocido: led", "REQ-001-07: 'led r 1'");
    expect_no_show(m, "REQ-001-07: ningún LED cambia");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-07: sin cambios");
}

static void test_REQ_001_07_unknown_with_room_occupied(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + WIN * TICK);
    unsigned m = mark();
    cmd_line("HOLA", T0 + WIN * TICK + 1U);
    cmd_line("ping", T0 + WIN * TICK + 2U);
    const char *const v[] = { "err comando desconocido: hola", "err comando desconocido: ping" };
    expect_lines(m, v, 2U, "REQ-001-07: palabra normalizada en el error");
    expect_no_show(m, "REQ-001-07: el rojo sigue");
    expect_state(HOUSE_IDLE, ROOM_COCINA, "REQ-001-07: cocina sigue ocupada");
}

static void test_REQ_001_07_too_long_line_in_idle(void)
{
    unsigned m = mark();
    cmd_too_long("hola mundo ", 'x', T0);
    expect_one_line(m, "err comando desconocido: hola", "NFR-001-4: línea > 64 B en reposo");
    expect_state(HOUSE_IDLE, ROOM_NONE, "NFR-001-4: sin cambios");
}

static void test_REQ_001_07_free_plus_70_spaces_is_invalid(void)
{
    /* O-1: "free" + 70 espacios es una línea de 74 B -> inválida, no libera. */
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + WIN * TICK);
    unsigned m = mark();
    cmd_too_long("free", ' ', T0 + WIN * TICK + 1U);
    expect_one_line(m, "err comando desconocido: free", "O-1: 'free' + 70 espacios en reposo");
    expect_no_show(m, "O-1: la línea larga no libera");
    expect_state(HOUSE_IDLE, ROOM_COCINA, "O-1: cocina sigue ocupada");
}

/* ================= REQ-001-09 free ================= */

static void test_REQ_001_09_free_in_idle_releases(void)
{
    open_window("comedor", ROOM_COMEDOR, T0);
    tick(T0 + WIN * TICK);
    unsigned m = mark();
    cmd_line("free", T0 + WIN * TICK + 100U);
    expect_show_first(m, ROOM_NONE, "REQ-001-09: free apaga los LEDs antes de 'Liberado'");
    expect_one_line(m, TXT_FREED, "REQ-001-09: free con comedor ocupado -> 'Liberado'");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-09: sin ocupación tras free");
}

static void test_REQ_001_09_free_in_window_cancels_count(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 12U * TICK);
    TEST_ASSERT_EQUAL_UINT8(12U, house_count(&s_house));
    uint32_t tf = T0 + 12U * TICK + TICK / 4U;
    unsigned m = mark();
    cmd_line("FREE", tf);
    expect_show_first(m, ROOM_NONE, "REQ-001-09: FREE en ventana apaga el rojo");
    expect_one_line(m, TXT_FREED, "REQ-001-09: FREE en ventana -> 'Liberado'");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-09: free desbloquea y libera");
    m = mark();
    for (uint32_t t = tf; t <= tf + 35U * TICK; t += TICK / 4U) {
        tick(t);
    }
    expect_nothing(m, "REQ-001-09: ninguna 'cuenta' ni 'listo' en 35 s tras free");
}

static void test_REQ_001_09_ocupado_right_after_free_starts_new_window(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 12U * TICK);
    uint32_t tf = T0 + 12U * TICK + 3U;
    cmd_line("FREE", tf);
    unsigned m = mark();
    cmd_line("ocupado sala", tf + 1U);
    expect_show_first(m, ROOM_SALA, "REQ-001-09: tras free se acepta 'ocupado sala'");
    expect_one_line(m, "ok sala", "REQ-001-09: 'ok sala' justo después de 'Liberado'");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(0U, house_count(&s_house),
        "REQ-001-09: la ventana nueva no hereda la cuenta anterior");
    /* Ventana nueva desde 'cuenta 1' en tf+1+TICK hasta 'listo'. */
    run_window_exact(tf + 1U);
}

static void test_REQ_001_09_free_without_occupation(void)
{
    unsigned m = mark();
    cmd_line("Free", T0);
    expect_one_line(m, TXT_NO_OCC, "REQ-001-09 (S-7): 'Free' sin ocupación");
    expect_no_show(m, "REQ-001-09: sin ocupación ningún LED cambia");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-09: sin cambios");
}

static void test_REQ_001_09_double_free(void)
{
    open_window("sala", ROOM_SALA, T0);
    tick(T0 + WIN * TICK);
    unsigned m = mark();
    cmd_line("free", T0 + WIN * TICK + 1U);
    expect_one_line(m, TXT_FREED, "REQ-001-09: primer free");
    m = mark();
    cmd_line("free", T0 + WIN * TICK + 2U);
    expect_one_line(m, TXT_NO_OCC, "REQ-001-09: el segundo free responde 'err sin ocupacion'");
    expect_no_show(m, "REQ-001-09: el segundo free no cambia ningún LED");
}

static void test_REQ_001_09_double_free_in_window(void)
{
    open_window("sala", ROOM_SALA, T0);
    cmd_line("free", T0 + TICK / 2U);
    unsigned m = mark();
    cmd_line("free", T0 + TICK / 2U + 1U);
    expect_one_line(m, TXT_NO_OCC, "REQ-001-09: free tras cancelar la ventana -> sin ocupación");
    expect_no_show(m, "REQ-001-09: sin cambio de LED");
}

static void test_REQ_001_09_free_with_arg_in_idle(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + WIN * TICK);
    unsigned m = mark();
    cmd_line("free cocina", T0 + WIN * TICK + 1U);
    expect_one_line(m, TXT_USE_FREE, "REQ-001-09 (S-8): 'free cocina' en reposo");
    expect_no_show(m, "REQ-001-09: el rojo sigue encendido");
    expect_state(HOUSE_IDLE, ROOM_COCINA, "REQ-001-09: cocina sigue ocupada");
}

static void test_REQ_001_09_free_with_arg_in_idle_without_occupation(void)
{
    unsigned m = mark();
    cmd_line("free cocina", T0);
    expect_one_line(m, TXT_USE_FREE, "REQ-001-09 (S-8): 'free cocina' sin ocupación");
    expect_no_show(m, "REQ-001-09: sin cambios de LED");
}

static void test_REQ_001_09_free_with_arg_in_window(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 4U * TICK);
    unsigned m = mark();
    cmd_line("free cocina", T0 + 4U * TICK + 1U);
    expect_one_line(m, TXT_BLOCK, "REQ-001-09 (S-8): 'free cocina' en ventana");
    expect_no_show(m, "REQ-001-09: el rojo sigue encendido");
    expect_state(HOUSE_WINDOW, ROOM_COCINA, "REQ-001-09: la ventana sigue");
    m = mark();
    tick(T0 + 5U * TICK);
    expect_one_line(m, "cuenta 5", "REQ-001-09: el contador continúa");
}

static void test_REQ_001_09_free_one_ms_before_expiry(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 29U * TICK);
    unsigned m = mark();
    cmd_line("free", T0 + 30U * TICK - 1U);
    expect_one_line(m, TXT_FREED, "REQ-001-09: free a 30*TICK-1");
    m = mark();
    tick(T0 + 30U * TICK);
    tick(T0 + 40U * TICK);
    expect_nothing(m, "REQ-001-09: ni 'cuenta 30' ni 'listo' tras free");
}

static void test_REQ_001_09_free_at_expiry_sees_listo_first(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + 29U * TICK);
    unsigned m = mark();
    cmd_line("free", T0 + 30U * TICK);
    const char *const v[] = { "cuenta 30", TXT_LISTO, TXT_FREED };
    expect_lines(m, v, 3U, "REQ-001-09: free al vencer: 'listo' y después 'Liberado'");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-09: liberado");
}

/* ================= REQ-001-10 tildes en house ================= */

static void test_REQ_001_10_ocupado_sala_utf8(void)
{
    unsigned m = mark();
    cmd_line("ocupado s\xC3\xA1la", T0);
    expect_one_line(m, "ok sala", "REQ-001-10: 'ocupado sála' -> 'ok sala'");
    expect_state(HOUSE_WINDOW, ROOM_SALA, "REQ-001-10");
}

static void test_REQ_001_10_ocupado_cocina_uppercase_utf8(void)
{
    unsigned m = mark();
    cmd_line("OCUPADO COC\xC3\x8DNA", T0);
    expect_one_line(m, "ok cocina", "REQ-001-10: 'OCUPADO COCÍNA' -> 'ok cocina'");
}

static void test_REQ_001_10_free_utf8_releases(void)
{
    open_window("cocina", ROOM_COCINA, T0);
    tick(T0 + WIN * TICK);
    unsigned m = mark();
    cmd_line("fr\xC3\xA9\xC3\xA9", T0 + WIN * TICK + 1U);
    expect_show_first(m, ROOM_NONE, "REQ-001-10: 'fréé' apaga el LED");
    expect_one_line(m, TXT_FREED, "REQ-001-10: 'fréé' -> 'Liberado'");
}

static void test_REQ_001_10_latin1_unknown_room(void)
{
    unsigned m = mark();
    cmd_line("ocupado sal\xE1", T0);
    expect_one_line(m, "err habitacion desconocida: sal\xE1",
        "REQ-001-10: Latin-1 E1 -> habitación desconocida");
    expect_no_show(m, "REQ-001-10: ningún LED cambia");
    expect_state(HOUSE_IDLE, ROOM_NONE, "REQ-001-10: sin ventana");
}

static void test_REQ_001_10_error_echo_is_normalized(void)
{
    unsigned m = mark();
    cmd_line("ocupado GAR\xC3\x81JE", T0);
    cmd_line("H\xC3\x93LA", T0);
    const char *const v[] = { "err habitacion desconocida: garaje", "err comando desconocido: hola" };
    expect_lines(m, v, 2U, "REQ-001-10: el eco de la palabra va normalizado");
}

/* ================= NFR-001-4 longitud de los textos ================= */

static void test_NFR_001_4_error_texts_with_max_arg_fit_64(void)
{
    command_t c;
    memset(&c, 0, sizeof c);
    memset(c.arg, 'z', CMD_ARG_MAX);
    c.arg[CMD_ARG_MAX] = '\0';

    unsigned m = mark();
    c.kind = CMD_ERR_UNKNOWN_ROOM;
    house_on_command(&s_house, &c, T0);
    c.kind = CMD_ERR_UNKNOWN_CMD;
    house_on_command(&s_house, &c, T0);
    TEST_ASSERT_EQUAL_UINT32(2U, lines_since(m));
    TEST_ASSERT_EQUAL_STRING_MESSAGE("err habitacion desconocida: zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz",
        line_at(m, 0U), "NFR-001-4: eco de 32 bytes completo y <= 64");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("err comando desconocido: zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz",
        line_at(m, 1U), "NFR-001-4: eco de 32 bytes completo y <= 64");
    /* tearDown comprueba además que ningún texto pasa de 64 bytes. */
}

static void test_NFR_001_4_command_flood_in_window(void)
{
    /* Ráfaga de 500 líneas en ventana: un error por línea y la cuenta intacta. */
    open_window("cocina", ROOM_COCINA, T0);
    unsigned m = mark();
    for (unsigned i = 0U; i < 500U; i++) {
        cmd_line("ocupado sala", T0 + (i * TICK) / 1000U);
    }
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(500U, lines_since(m), "NFR-001-4: un error por línea");
    for (unsigned i = 0U; i < 500U; i++) {
        TEST_ASSERT_EQUAL_STRING(TXT_BLOCK, line_at(m, i));
    }
    expect_state(HOUSE_WINDOW, ROOM_COCINA, "NFR-001-4: la ventana sigue");
    m = mark();
    tick(T0 + WIN * TICK);
    TEST_ASSERT_EQUAL_UINT32(31U, lines_since(m));
    m = mark();
    cmd_line("ocupado sala", T0 + WIN * TICK + 1U);
    expect_one_line(m, "ok sala", "NFR-001-4: tras 'listo' un comando válido se acepta");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_REQ_001_04_tick_constant_matches_build_variant);
    RUN_TEST(test_REQ_001_02_init_is_idle_without_io);
    RUN_TEST(test_REQ_001_02_ocupado_cocina_ok_and_window);
    RUN_TEST(test_REQ_001_02_ocupado_sala_with_spaces);
    RUN_TEST(test_REQ_001_02_ocupado_comedor_mixed_case);
    RUN_TEST(test_REQ_001_02_ocupado_without_room_usage_error);
    RUN_TEST(test_REQ_001_02_ocupado_two_args_usage_error);
    RUN_TEST(test_REQ_001_02_ocupado_garaje_unknown_room);
    RUN_TEST(test_REQ_001_02_errors_keep_previous_occupation);
    RUN_TEST(test_REQ_001_02_empty_line_in_idle_no_effect);
    RUN_TEST(test_REQ_001_03_change_room_after_window);
    RUN_TEST(test_REQ_001_03_same_room_again_restarts_window);
    RUN_TEST(test_REQ_001_03_each_room_shows_its_own);
    RUN_TEST(test_REQ_001_04_cuenta_exactly_at_each_deadline);
    RUN_TEST(test_REQ_001_04_full_sequence_exact_texts);
    RUN_TEST(test_REQ_001_04_all_deadlines_in_one_call);
    RUN_TEST(test_REQ_001_04_much_later_call_still_stops_at_30);
    RUN_TEST(test_REQ_001_04_cuenta30_and_listo_same_call);
    RUN_TEST(test_REQ_001_04_several_overdue_deadlines_recovered);
    RUN_TEST(test_REQ_001_04_repeated_tick_same_instant_no_duplicates);
    RUN_TEST(test_REQ_001_04_rejects_at_29_9_s_accepts_after_listo);
    RUN_TEST(test_REQ_001_04_command_at_expiry_sees_listo_first);
    RUN_TEST(test_REQ_001_04_command_one_ms_before_expiry_rejected);
    RUN_TEST(test_REQ_001_04_uint32_wraparound_0xFFFFF000);
    RUN_TEST(test_REQ_001_04_uint32_wraparound_mid_window);
    RUN_TEST(test_REQ_001_04_window_start_at_zero);
    RUN_TEST(test_NFR_001_2_deadlines_are_absolute_no_drift);
    RUN_TEST(test_NFR_001_2_block_errors_do_not_shift_cadence);
    RUN_TEST(test_REQ_001_05_rejects_ocupado_in_window);
    RUN_TEST(test_REQ_001_05_rejects_same_room_in_window);
    RUN_TEST(test_REQ_001_05_five_commands_five_errors_nothing_queued);
    RUN_TEST(test_REQ_001_05_every_non_free_kind_rejected);
    RUN_TEST(test_REQ_001_05_blank_line_in_window_no_response);
    RUN_TEST(test_REQ_001_05_too_long_line_in_window_blocked);
    RUN_TEST(test_REQ_001_05_too_long_blank_line_in_window_no_response);
    RUN_TEST(test_REQ_001_05_accepts_after_listo);
    RUN_TEST(test_REQ_001_06_led_kept_after_listo);
    RUN_TEST(test_REQ_001_07_led_r_1_unknown);
    RUN_TEST(test_REQ_001_07_unknown_with_room_occupied);
    RUN_TEST(test_REQ_001_07_too_long_line_in_idle);
    RUN_TEST(test_REQ_001_07_free_plus_70_spaces_is_invalid);
    RUN_TEST(test_REQ_001_09_free_in_idle_releases);
    RUN_TEST(test_REQ_001_09_free_in_window_cancels_count);
    RUN_TEST(test_REQ_001_09_ocupado_right_after_free_starts_new_window);
    RUN_TEST(test_REQ_001_09_free_without_occupation);
    RUN_TEST(test_REQ_001_09_double_free);
    RUN_TEST(test_REQ_001_09_double_free_in_window);
    RUN_TEST(test_REQ_001_09_free_with_arg_in_idle);
    RUN_TEST(test_REQ_001_09_free_with_arg_in_idle_without_occupation);
    RUN_TEST(test_REQ_001_09_free_with_arg_in_window);
    RUN_TEST(test_REQ_001_09_free_one_ms_before_expiry);
    RUN_TEST(test_REQ_001_09_free_at_expiry_sees_listo_first);
    RUN_TEST(test_REQ_001_10_ocupado_sala_utf8);
    RUN_TEST(test_REQ_001_10_ocupado_cocina_uppercase_utf8);
    RUN_TEST(test_REQ_001_10_free_utf8_releases);
    RUN_TEST(test_REQ_001_10_latin1_unknown_room);
    RUN_TEST(test_REQ_001_10_error_echo_is_normalized);
    RUN_TEST(test_NFR_001_4_error_texts_with_max_arg_fit_64);
    RUN_TEST(test_NFR_001_4_command_flood_in_window);
    return UNITY_END();
}
