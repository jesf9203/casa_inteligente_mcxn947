/*
 * Unit tests de src/lib/byte_ring (búfer circular de bytes).
 *
 * Interfaz (DES-001, src/lib/byte_ring.h): capacidad útil = size (potencia de
 * 2 en [2, 32768]); put devuelve false si está lleno y NO sobrescribe; get
 * devuelve false si está vacío. Es la base de los búferes RX/TX de la
 * consola, así que lo que se verifica aquí sostiene NFR-001-4 (robustez de la
 * UART: un anillo lleno descarta, nunca corrompe ni desborda).
 *
 * El almacenamiento va rodeado de bytes centinela para detectar escrituras
 * fuera de rango también sin ASan (el gcc de MinGW no lo trae).
 */
#include <stdint.h>
#include <string.h>

#include "lib/byte_ring.h"
#include "unity.h"

#define GUARD_LEN   16U
#define GUARD_BYTE  0xA5U
#define MAX_SIZE    32768U

/* [GUARD][storage de hasta MAX_SIZE][GUARD] */
static uint8_t s_mem[GUARD_LEN + MAX_SIZE + GUARD_LEN];
static uint8_t *const s_storage = &s_mem[GUARD_LEN];
static byte_ring_t s_ring;
static uint16_t s_size;

static void ring_setup(uint16_t size)
{
    memset(s_mem, GUARD_BYTE, sizeof s_mem);
    s_size = size;
    byte_ring_init(&s_ring, s_storage, size);
}

/* Los centinelas antes del almacenamiento y después de s_size bytes siguen intactos. */
static void assert_guards_intact(void)
{
    for (uint32_t i = 0U; i < GUARD_LEN; i++) {
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(GUARD_BYTE, s_mem[i],
            "NFR-001-4: byte_ring escribio antes del inicio del almacenamiento");
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(GUARD_BYTE, s_storage[s_size + i],
            "NFR-001-4: byte_ring escribio despues del final del almacenamiento");
    }
}

static void assert_counts(uint16_t used)
{
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(used, byte_ring_used(&s_ring), "byte_ring_used");
    TEST_ASSERT_EQUAL_UINT16_MESSAGE((uint16_t)(s_size - used), byte_ring_free(&s_ring),
                                     "byte_ring_free (debe ser size - used)");
}

void setUp(void)
{
    ring_setup(8U);
}

void tearDown(void)
{
}

/* ---------------------------------------------------------------- vacío */

static void test_init_leaves_ring_empty_with_full_capacity_free(void)
{
    assert_counts(0U);
}

static void test_get_on_empty_returns_false_and_does_not_touch_output(void)
{
    uint8_t out = 0x5AU;
    TEST_ASSERT_FALSE_MESSAGE(byte_ring_get(&s_ring, &out), "get en vacio debe devolver false");
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x5AU, out, "get en vacio no debe escribir *b");
    assert_counts(0U);
}

static void test_get_after_draining_returns_false(void)
{
    uint8_t out;
    TEST_ASSERT_TRUE(byte_ring_put(&s_ring, 1U));
    TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
    TEST_ASSERT_FALSE_MESSAGE(byte_ring_get(&s_ring, &out), "tras vaciar, get debe devolver false");
    assert_counts(0U);
}

/* ------------------------------------------------------------- FIFO */

static void test_put_then_get_preserves_fifo_order_and_values(void)
{
    const uint8_t data[] = { 0x00U, 0x7FU, 0x80U, 0xFFU, 'o', 'k' };
    for (uint32_t i = 0U; i < sizeof data; i++) {
        TEST_ASSERT_TRUE(byte_ring_put(&s_ring, data[i]));
        assert_counts((uint16_t)(i + 1U));
    }
    for (uint32_t i = 0U; i < sizeof data; i++) {
        uint8_t out = 0U;
        TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(data[i], out, "orden FIFO o valor alterado");
    }
    assert_counts(0U);
    assert_guards_intact();
}

/* ---------------------------------------------- lleno (NFR-001-4) */

static void test_NFR_001_4_capacity_is_exactly_size(void)
{
    for (uint16_t i = 0U; i < s_size; i++) {
        TEST_ASSERT_TRUE_MESSAGE(byte_ring_put(&s_ring, (uint8_t)i),
                                 "la capacidad util debe ser size completo");
    }
    assert_counts(s_size);
    TEST_ASSERT_EQUAL_UINT16(0U, byte_ring_free(&s_ring));
    assert_guards_intact();
}

static void test_NFR_001_4_put_on_full_returns_false_and_does_not_overwrite(void)
{
    for (uint16_t i = 0U; i < s_size; i++) {
        TEST_ASSERT_TRUE(byte_ring_put(&s_ring, (uint8_t)(0x10U + i)));
    }
    /* Ráfaga sobre el anillo lleno: todo se rechaza. */
    for (uint32_t i = 0U; i < 1000U; i++) {
        TEST_ASSERT_FALSE_MESSAGE(byte_ring_put(&s_ring, 0xEEU),
                                  "NFR-001-4: put en lleno debe devolver false");
    }
    assert_counts(s_size);
    assert_guards_intact();

    for (uint16_t i = 0U; i < s_size; i++) {
        uint8_t out = 0U;
        TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
        TEST_ASSERT_EQUAL_HEX8_MESSAGE((uint8_t)(0x10U + i), out,
                                       "NFR-001-4: un put en lleno sobrescribio datos");
    }
    uint8_t out;
    TEST_ASSERT_FALSE(byte_ring_get(&s_ring, &out));
}

static void test_NFR_001_4_accepts_again_after_one_get_on_full(void)
{
    uint8_t out;
    for (uint16_t i = 0U; i < s_size; i++) {
        TEST_ASSERT_TRUE(byte_ring_put(&s_ring, (uint8_t)i));
    }
    TEST_ASSERT_FALSE(byte_ring_put(&s_ring, 0xEEU));
    TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
    TEST_ASSERT_EQUAL_HEX8(0U, out);
    assert_counts((uint16_t)(s_size - 1U));

    TEST_ASSERT_TRUE_MESSAGE(byte_ring_put(&s_ring, 0xABU), "tras liberar 1 byte, put debe aceptar");
    TEST_ASSERT_FALSE(byte_ring_put(&s_ring, 0xEEU));
    for (uint16_t i = 1U; i < s_size; i++) {
        TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
        TEST_ASSERT_EQUAL_HEX8((uint8_t)i, out);
    }
    TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xABU, out, "el byte escrito tras el hueco se perdio");
    assert_counts(0U);
    assert_guards_intact();
}

/* ------------------------------------------- vuelta del índice */

/* Productor y consumidor desfasados: el contenido sobrevive a muchas vueltas
 * del índice interno y a la vuelta de los contadores de 16 bits. */
static void run_interleaved(uint16_t size, uint32_t total_bytes, uint16_t lag)
{
    ring_setup(size);
    uint32_t written = 0U;
    uint32_t read = 0U;

    while (read < total_bytes) {
        /* Mantener 'lag' bytes en vuelo (o lo que quepa). */
        while ((written < total_bytes) && ((written - read) < lag)) {
            TEST_ASSERT_TRUE(byte_ring_put(&s_ring, (uint8_t)(written * 7U + 3U)));
            written++;
        }
        TEST_ASSERT_EQUAL_UINT16((uint16_t)(written - read), byte_ring_used(&s_ring));
        uint8_t out = 0U;
        TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
        TEST_ASSERT_EQUAL_HEX8_MESSAGE((uint8_t)(read * 7U + 3U), out,
                                       "dato alterado al dar la vuelta el indice");
        read++;
    }
    assert_counts(0U);
    assert_guards_intact();
}

static void test_wraps_many_times_with_small_ring(void)
{
    /* 200 000 bytes por un anillo de 8: > 3 vueltas de los contadores de 16 bits. */
    run_interleaved(8U, 200000U, 5U);
}

static void test_minimum_size_2_works_across_wrap(void)
{
    ring_setup(2U);
    TEST_ASSERT_TRUE(byte_ring_put(&s_ring, 1U));
    TEST_ASSERT_TRUE(byte_ring_put(&s_ring, 2U));
    TEST_ASSERT_FALSE(byte_ring_put(&s_ring, 3U));
    run_interleaved(2U, 70000U, 2U);
}

static void test_counters_wrap_while_ring_is_full(void)
{
    /* Llevar los contadores libres justo antes de 65536 con el anillo lleno. */
    ring_setup(8U);
    uint8_t out;
    for (uint32_t i = 0U; i < 65530U; i++) {
        TEST_ASSERT_TRUE(byte_ring_put(&s_ring, (uint8_t)i));
        TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
    }
    for (uint16_t i = 0U; i < 8U; i++) {
        TEST_ASSERT_TRUE(byte_ring_put(&s_ring, (uint8_t)(0xC0U + i)));
    }
    assert_counts(8U);
    TEST_ASSERT_FALSE_MESSAGE(byte_ring_put(&s_ring, 0xEEU),
                              "lleno no detectado cuando head da la vuelta y tail no");
    for (uint16_t i = 0U; i < 8U; i++) {
        TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
        TEST_ASSERT_EQUAL_HEX8((uint8_t)(0xC0U + i), out);
    }
    TEST_ASSERT_FALSE(byte_ring_get(&s_ring, &out));
    assert_guards_intact();
}

static void test_NFR_001_4_maximum_size_32768_fills_and_drains(void)
{
    ring_setup((uint16_t)MAX_SIZE);
    for (uint32_t i = 0U; i < MAX_SIZE; i++) {
        TEST_ASSERT_TRUE(byte_ring_put(&s_ring, (uint8_t)(i ^ 0x5AU)));
    }
    assert_counts((uint16_t)MAX_SIZE);
    TEST_ASSERT_FALSE(byte_ring_put(&s_ring, 0xEEU));
    assert_guards_intact();
    for (uint32_t i = 0U; i < MAX_SIZE; i++) {
        uint8_t out;
        TEST_ASSERT_TRUE(byte_ring_get(&s_ring, &out));
        TEST_ASSERT_EQUAL_HEX8((uint8_t)(i ^ 0x5AU), out);
    }
    assert_counts(0U);
    /* Segunda pasada: los contadores pasan por 65536 con el anillo lleno. */
    run_interleaved((uint16_t)MAX_SIZE, 3U * MAX_SIZE, (uint16_t)MAX_SIZE);
}

static void test_two_rings_are_independent(void)
{
    uint8_t a_mem[4];
    uint8_t b_mem[4];
    byte_ring_t a;
    byte_ring_t b;
    uint8_t out;
    byte_ring_init(&a, a_mem, 4U);
    byte_ring_init(&b, b_mem, 4U);
    TEST_ASSERT_TRUE(byte_ring_put(&a, 'a'));
    TEST_ASSERT_EQUAL_UINT16(1U, byte_ring_used(&a));
    TEST_ASSERT_EQUAL_UINT16(0U, byte_ring_used(&b));
    TEST_ASSERT_FALSE(byte_ring_get(&b, &out));
    TEST_ASSERT_TRUE(byte_ring_get(&a, &out));
    TEST_ASSERT_EQUAL_HEX8('a', out);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_leaves_ring_empty_with_full_capacity_free);
    RUN_TEST(test_get_on_empty_returns_false_and_does_not_touch_output);
    RUN_TEST(test_get_after_draining_returns_false);
    RUN_TEST(test_put_then_get_preserves_fifo_order_and_values);
    RUN_TEST(test_NFR_001_4_capacity_is_exactly_size);
    RUN_TEST(test_NFR_001_4_put_on_full_returns_false_and_does_not_overwrite);
    RUN_TEST(test_NFR_001_4_accepts_again_after_one_get_on_full);
    RUN_TEST(test_wraps_many_times_with_small_ring);
    RUN_TEST(test_minimum_size_2_works_across_wrap);
    RUN_TEST(test_counters_wrap_while_ring_is_full);
    RUN_TEST(test_NFR_001_4_maximum_size_32768_fills_and_drains);
    RUN_TEST(test_two_rings_are_independent);
    return UNITY_END();
}
