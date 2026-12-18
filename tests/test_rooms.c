/*
 * Unit tests de src/app/rooms y src/app/boot_sequence.
 *
 * Hito H1: solo existe boot_sequence (la tabla de la secuencia de arranque).
 * Los tests de rooms (REQ-001-03) se añaden aquí en H2.
 *
 * REQ-001-08 (criterio 1): rojo, luego verde, luego azul, cada color en
 * solitario entre 150 y 500 ms (S-4); después los tres apagados y el banner.
 * REQ-001-01: banner y "ready" en <= 3 s desde el reset, así que la
 * secuencia más el envío del banner tiene que caber en 3 s.
 * Lo que hace main con la tabla (un color cada vez y apagar al final) se
 * verifica en Renode (renode/tests/boot.robot).
 */
#include <stdint.h>

#include "app/boot_sequence.h"
#include "app/led_color.h"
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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_REQ_001_08_boot_sequence_order_and_timing);
    RUN_TEST(test_REQ_001_08_boot_step_constant_within_s4);
    RUN_TEST(test_REQ_001_08_boot_colors_are_distinct_and_valid);
    RUN_TEST(test_REQ_001_01_boot_sequence_plus_banner_fits_in_3s);
    return UNITY_END();
}
