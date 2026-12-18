/*
 * Unit tests de src/app/rooms y src/app/boot_sequence.
 *
 * rooms (REQ-001-03, mapeo de la FEAT): cocina = rojo, sala = azul,
 * comedor = verde; room_from_word compara byte a byte una palabra YA
 * normalizada (REQ-001-02/-10: la normalización la hace text_norm).
 *
 * REQ-001-08 (criterio 1): rojo, luego verde, luego azul, cada color en
 * solitario entre 150 y 500 ms (S-4); después los tres apagados y el banner.
 * REQ-001-01: banner y "ready" en <= 3 s desde el reset, así que la
 * secuencia más el envío del banner tiene que caber en 3 s.
 * Lo que hace main con la tabla (un color cada vez y apagar al final) se
 * verifica en Renode (renode/tests/boot.robot).
 */
#include <stdint.h>
#include <string.h>

#include "app/boot_sequence.h"
#include "app/led_color.h"
#include "app/rooms.h"
#include "unity.h"

#define S4_MIN_ON_MS        150U
#define S4_MAX_ON_MS        500U
#define BOOT_BUDGET_MS      3000U

/* Cota del envío de banner + "ready" a 115200 8N1 (10 bits por byte):
 * hasta 64 B de banner + "\r\n" + "ready\r\n" = 73 B -> 6,4 ms; se redondea
 * a 10 ms. Es una cota de la consola, no de la tabla. */
#define BANNER_TX_BOUND_MS  10U

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_REQ_001_08_boot_sequence_order_and_timing(void)
{
    static const led_color_t expected[] = { LED_COLOR_RED, LED_COLOR_GREEN, LED_COLOR_BLUE };

    TEST_ASSERT_EQUAL_UINT32_MESSAGE(3U, BOOT_STEP_COUNT,
        "REQ-001-08: la secuencia de arranque tiene exactamente 3 pasos (R, G, B)");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(3U, sizeof g_boot_sequence / sizeof g_boot_sequence[0],
        "REQ-001-08: la tabla g_boot_sequence no tiene BOOT_STEP_COUNT entradas");

    for (uint32_t i = 0U; i < BOOT_STEP_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(expected[i], g_boot_sequence[i].color,
            "REQ-001-08: el orden debe ser rojo -> verde -> azul");
        TEST_ASSERT_GREATER_OR_EQUAL_UINT32_MESSAGE(S4_MIN_ON_MS, g_boot_sequence[i].on_ms,
            "REQ-001-08 (S-4): cada color debe durar al menos 150 ms");
        TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(S4_MAX_ON_MS, g_boot_sequence[i].on_ms,
            "REQ-001-08 (S-4): cada color debe durar como mucho 500 ms");
    }
}

static void test_REQ_001_08_boot_step_constant_within_s4(void)
{
    TEST_ASSERT_GREATER_OR_EQUAL_UINT32_MESSAGE(S4_MIN_ON_MS, BOOT_STEP_ON_MS,
        "REQ-001-08 (S-4): BOOT_STEP_ON_MS < 150 ms");
    TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(S4_MAX_ON_MS, BOOT_STEP_ON_MS,
        "REQ-001-08 (S-4): BOOT_STEP_ON_MS > 500 ms");
}

static void test_REQ_001_08_boot_colors_are_distinct_and_valid(void)
{
    for (uint32_t i = 0U; i < BOOT_STEP_COUNT; i++) {
        TEST_ASSERT_TRUE_MESSAGE(g_boot_sequence[i].color < LED_COLOR_COUNT,
            "REQ-001-08: color fuera de led_color_t");
        for (uint32_t j = i + 1U; j < BOOT_STEP_COUNT; j++) {
            TEST_ASSERT_NOT_EQUAL_MESSAGE(g_boot_sequence[i].color, g_boot_sequence[j].color,
                "REQ-001-08: un color se repite en la secuencia de arranque");
        }
    }
}

static void test_REQ_001_01_boot_sequence_plus_banner_fits_in_3s(void)
{
    uint32_t total_ms = 0U;
    for (uint32_t i = 0U; i < BOOT_STEP_COUNT; i++) {
        total_ms += g_boot_sequence[i].on_ms;
    }
    TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(BOOT_BUDGET_MS - BANNER_TX_BOUND_MS, total_ms,
        "REQ-001-01/-08: secuencia + banner + ready no caben en 3 s desde el reset");
}

/* ---------- rooms (H2) ---------- */

static void test_REQ_001_03_room_led_mapping(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(LED_COLOR_RED, room_led(ROOM_COCINA),
        "REQ-001-03: cocina -> LED rojo");
    TEST_ASSERT_EQUAL_INT_MESSAGE(LED_COLOR_BLUE, room_led(ROOM_SALA),
        "REQ-001-03: sala -> LED azul");
    TEST_ASSERT_EQUAL_INT_MESSAGE(LED_COLOR_GREEN, room_led(ROOM_COMEDOR),
        "REQ-001-03: comedor -> LED verde");
    TEST_ASSERT_EQUAL_INT_MESSAGE(LED_COLOR_COUNT, room_led(ROOM_NONE),
        "REQ-001-03: ROOM_NONE -> LED_COLOR_COUNT (ningún LED)");
}

static void test_REQ_001_03_each_room_has_its_own_led(void)
{
    /* Una habitación a la vez: cada habitación se indica con un LED distinto. */
    TEST_ASSERT_NOT_EQUAL(room_led(ROOM_COCINA), room_led(ROOM_SALA));
    TEST_ASSERT_NOT_EQUAL(room_led(ROOM_COCINA), room_led(ROOM_COMEDOR));
    TEST_ASSERT_NOT_EQUAL(room_led(ROOM_SALA), room_led(ROOM_COMEDOR));
}

static void test_REQ_001_02_room_names(void)
{
    TEST_ASSERT_EQUAL_STRING_MESSAGE("cocina", room_name(ROOM_COCINA), "REQ-001-02: nombre de cocina");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("sala", room_name(ROOM_SALA), "REQ-001-02: nombre de sala");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("comedor", room_name(ROOM_COMEDOR), "REQ-001-02: nombre de comedor");
    TEST_ASSERT_NOT_NULL_MESSAGE(room_name(ROOM_NONE), "room_name nunca devuelve NULL");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", room_name(ROOM_NONE), "ROOM_NONE -> \"\"");
}

static void test_REQ_001_02_room_from_word_exact(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_COCINA, room_from_word("cocina", 6U), "REQ-001-02: 'cocina'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_SALA, room_from_word("sala", 4U), "REQ-001-02: 'sala'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_COMEDOR, room_from_word("comedor", 7U), "REQ-001-02: 'comedor'");
}

static void test_REQ_001_02_room_from_word_round_trip(void)
{
    static const room_t rooms[] = { ROOM_COCINA, ROOM_SALA, ROOM_COMEDOR };
    for (unsigned i = 0U; i < 3U; i++) {
        const char *n = room_name(rooms[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(rooms[i], room_from_word(n, strlen(n)),
            "REQ-001-02: room_from_word(room_name(r)) != r");
    }
}

static void test_REQ_001_02_room_from_word_uses_len_not_nul(void)
{
    /* La palabra no está terminada en NUL: solo cuentan len bytes. */
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_COCINA, room_from_word("cocinaXYZ", 6U),
        "REQ-001-02: room_from_word debe usar len, no buscar el NUL");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_NONE, room_from_word("sala", 3U),
        "REQ-001-02: 'sal' (len 3) no es 'sala'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_NONE, room_from_word("salas", 5U),
        "REQ-001-02: 'salas' no es 'sala'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_NONE, room_from_word("", 0U),
        "REQ-001-02: palabra vacía -> ROOM_NONE");
}

static void test_REQ_001_02_room_from_word_rejects_unknown(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_NONE, room_from_word("garaje", 6U), "REQ-001-02: 'garaje'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_NONE, room_from_word("coc", 3U), "REQ-001-02: prefijo 'coc'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_NONE, room_from_word("comedo", 6U), "REQ-001-02: 'comedo'");
}

static void test_REQ_001_10_room_from_word_expects_normalized_input(void)
{
    /* Contrato: la palabra ya viene normalizada; la comparación es exacta. */
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_NONE, room_from_word("Cocina", 6U),
        "REQ-001-10: room_from_word compara byte a byte (normaliza text_norm)");
    TEST_ASSERT_EQUAL_INT_MESSAGE(ROOM_NONE, room_from_word("s\xC3\xA1la", 5U),
        "REQ-001-10: room_from_word no quita tildes (lo hace text_norm)");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_REQ_001_08_boot_sequence_order_and_timing);
    RUN_TEST(test_REQ_001_08_boot_step_constant_within_s4);
    RUN_TEST(test_REQ_001_08_boot_colors_are_distinct_and_valid);
    RUN_TEST(test_REQ_001_01_boot_sequence_plus_banner_fits_in_3s);
    RUN_TEST(test_REQ_001_03_room_led_mapping);
    RUN_TEST(test_REQ_001_03_each_room_has_its_own_led);
    RUN_TEST(test_REQ_001_02_room_names);
    RUN_TEST(test_REQ_001_02_room_from_word_exact);
    RUN_TEST(test_REQ_001_02_room_from_word_round_trip);
    RUN_TEST(test_REQ_001_02_room_from_word_uses_len_not_nul);
    RUN_TEST(test_REQ_001_02_room_from_word_rejects_unknown);
    RUN_TEST(test_REQ_001_10_room_from_word_expects_normalized_input);
    return UNITY_END();
}
