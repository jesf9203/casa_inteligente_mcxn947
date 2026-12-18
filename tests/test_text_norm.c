/*
 * Unit tests de src/app/text_norm (REQ-001-10: comparación sin mayúsculas ni
 * tildes).
 *
 * Contrato (DES-001, text_norm.h): normaliza in situ len bytes y devuelve la
 * nueva longitud (<= len).
 *  - 'A'..'Z' -> 'a'..'z'
 *  - UTF-8 C3 A1|81 -> a, C3 A9|89 -> e, C3 AD|8D -> i, C3 B3|93 -> o,
 *    C3 BA|9A -> u (2 bytes -> 1)
 *  - cualquier otro byte (C3 seguido de otra cosa, C3 al final, Latin-1,
 *    0x80..0xFF sueltos) se copia sin cambios.
 *
 * Las entradas se copian a un búfer del heap del tamaño exacto (sin NUL) para
 * que ASan detecte cualquier lectura o escritura más allá de len.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "app/text_norm.h"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

/* Normaliza una copia exacta (heap, sin NUL) de in[0..in_len) y comprueba que
 * el resultado es exp[0..exp_len). */
static void check_norm(const char *in, size_t in_len, const char *exp, size_t exp_len,
                       const char *msg)
{
    char *buf = (char *)malloc(in_len > 0U ? in_len : 1U);
    TEST_ASSERT_NOT_NULL(buf);
    if (in_len > 0U) {
        memcpy(buf, in, in_len);
    }
    size_t out_len = text_norm(buf, in_len);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE((uint32_t)exp_len, (uint32_t)out_len, msg);
    if (exp_len > 0U) {
        TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(exp, buf, exp_len, msg);
    }
    free(buf);
}

#define CHECK(in, exp, msg) check_norm((in), sizeof(in) - 1U, (exp), sizeof(exp) - 1U, (msg))

static void test_REQ_001_10_ascii_uppercase_to_lowercase(void)
{
    CHECK("OCUPADO COCINA", "ocupado cocina", "REQ-001-10: A-Z debe pasar a a-z");
    CHECK("FrEe", "free", "REQ-001-10: mayúsculas mezcladas");
    CHECK("ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz",
          "REQ-001-10: todo el rango A-Z");
}

static void test_REQ_001_10_ascii_non_letters_unchanged(void)
{
    /* Bordes del rango A-Z ('@' = 'A'-1, '[' = 'Z'+1) y otros ASCII. */
    CHECK("@[`{ 0123456789\t-_.:", "@[`{ 0123456789\t-_.:",
          "REQ-001-10: los ASCII que no son A-Z no cambian");
    CHECK("ocupado sala", "ocupado sala", "REQ-001-10: minúsculas sin cambios");
}

static void test_REQ_001_10_every_byte_outside_rules_is_identity(void)
{
    /* Los 256 valores de byte, uno a uno, salvo A-Z: ninguno cambia. C3 suelto
     * (al final del búfer) tampoco. */
    for (unsigned b = 0U; b < 256U; b++) {
        char in = (char)b;
        char exp = (b >= 'A' && b <= 'Z') ? (char)(b + 32U) : (char)b;
        check_norm(&in, 1U, &exp, 1U, "REQ-001-10: byte suelto transformado indebidamente");
    }
}

static void test_REQ_001_10_utf8_lowercase_acute_vowels(void)
{
    CHECK("\xC3\xA1", "a", "REQ-001-10: C3 A1 (á) -> a");
    CHECK("\xC3\xA9", "e", "REQ-001-10: C3 A9 (é) -> e");
    CHECK("\xC3\xAD", "i", "REQ-001-10: C3 AD (í) -> i");
    CHECK("\xC3\xB3", "o", "REQ-001-10: C3 B3 (ó) -> o");
    CHECK("\xC3\xBA", "u", "REQ-001-10: C3 BA (ú) -> u");
}

static void test_REQ_001_10_utf8_uppercase_acute_vowels(void)
{
    CHECK("\xC3\x81", "a", "REQ-001-10: C3 81 (Á) -> a");
    CHECK("\xC3\x89", "e", "REQ-001-10: C3 89 (É) -> e");
    CHECK("\xC3\x8D", "i", "REQ-001-10: C3 8D (Í) -> i");
    CHECK("\xC3\x93", "o", "REQ-001-10: C3 93 (Ó) -> o");
    CHECK("\xC3\x9A", "u", "REQ-001-10: C3 9A (Ú) -> u");
}

static void test_REQ_001_10_utf8_inside_words_shrinks_length(void)
{
    CHECK("s\xC3\xA1la", "sala", "REQ-001-10: sála -> sala (longitud 5 -> 4)");
    CHECK("OCUPADO COC\xC3\x8DNA", "ocupado cocina", "REQ-001-10: COCÍNA -> cocina");
    CHECK("fr\xC3\xA9\xC3\xA9", "free", "REQ-001-10: fréé -> free (6 -> 4)");
    CHECK("\xC3\x81\xC3\x89\xC3\x8D\xC3\x93\xC3\x9A\xC3\xA1\xC3\xA9\xC3\xAD\xC3\xB3\xC3\xBA",
          "aeiouaeiou", "REQ-001-10: las 10 secuencias seguidas (20 -> 10)");
}

static void test_REQ_001_10_c3_at_end_unchanged(void)
{
    CHECK("sal\xC3", "sal\xC3", "REQ-001-10: C3 al final (secuencia incompleta) no cambia");
    CHECK("\xC3", "\xC3", "REQ-001-10: C3 solo no cambia");
}

static void test_REQ_001_10_c3_c3_a1_keeps_first_c3(void)
{
    /* El primer C3 no va seguido de una vocal: se copia; el segundo C3 A1 -> a. */
    CHECK("\xC3\xC3\xA1", "\xC3" "a", "REQ-001-10: C3 C3 A1 -> C3 'a'");
}

static void test_REQ_001_10_enye_and_other_utf8_unchanged(void)
{
    CHECK("ba\xC3\xB1o", "ba\xC3\xB1o", "REQ-001-10: ñ (C3 B1) no se transforma");
    CHECK("\xC3\x91", "\xC3\x91", "REQ-001-10: Ñ (C3 91) no se transforma");
    CHECK("\xC3\xBC", "\xC3\xBC", "REQ-001-10: ü (C3 BC) no se transforma");
    CHECK("\xC3\xA0", "\xC3\xA0", "REQ-001-10: à (C3 A0, tilde grave) no se transforma");
    CHECK("\xC3" "A", "\xC3" "a", "REQ-001-10: C3 seguido de 'A' ASCII: C3 se copia, A -> a");
}

static void test_REQ_001_10_latin1_single_byte_unchanged(void)
{
    CHECK("sal\xE1", "sal\xE1", "REQ-001-10: Latin-1 E1 (á de un byte) no se transforma");
    CHECK("\xC1\xC9\xCD\xD3\xDA", "\xC1\xC9\xCD\xD3\xDA",
          "REQ-001-10: Latin-1 ÁÉÍÓÚ no se transforman");
}

static void test_REQ_001_10_lone_continuation_bytes_unchanged(void)
{
    CHECK("\xA1\x81 sala", "\xA1\x81 sala", "REQ-001-10: bytes de continuación sueltos no cambian");
}

static void test_REQ_001_10_zero_length(void)
{
    char dummy = 'X';
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0U, (uint32_t)text_norm(&dummy, 0U),
        "REQ-001-10: len 0 debe devolver 0");
    TEST_ASSERT_EQUAL_CHAR_MESSAGE('X', dummy, "REQ-001-10: len 0 no debe tocar el búfer");
}

static void test_REQ_001_10_does_not_touch_bytes_past_len(void)
{
    /* Solo se normalizan los primeros len bytes; lo que sigue no se modifica. */
    char buf[] = "AB\xC3\xA1" "CD";
    size_t n = text_norm(buf, 2U);
    TEST_ASSERT_EQUAL_UINT32(2U, (uint32_t)n);
    TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE("ab\xC3\xA1" "CD", buf, 6U,
        "REQ-001-10: text_norm modificó bytes más allá de len");
}

static void test_REQ_001_10_split_sequence_at_len_boundary(void)
{
    /* La C3 queda dentro y la A1 fuera de len: C3 es "C3 al final" y se copia. */
    char buf[] = "s\xC3\xA1";
    size_t n = text_norm(buf, 2U);
    TEST_ASSERT_EQUAL_UINT32(2U, (uint32_t)n);
    TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE("s\xC3\xA1", buf, 3U,
        "REQ-001-10: text_norm leyó o combinó un byte más allá de len");
}

static void test_NFR_001_4_max_line_all_accents(void)
{
    /* 64 bytes = 32 vocales acentuadas -> 32 vocales ASCII. */
    char in[64];
    char exp[32];
    for (unsigned i = 0U; i < 32U; i++) {
        in[2U * i] = (char)0xC3;
        in[2U * i + 1U] = (char)0x9A;
        exp[i] = 'u';
    }
    check_norm(in, sizeof in, exp, sizeof exp, "NFR-001-4: línea de 64 B solo con tildes");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_REQ_001_10_ascii_uppercase_to_lowercase);
    RUN_TEST(test_REQ_001_10_ascii_non_letters_unchanged);
    RUN_TEST(test_REQ_001_10_every_byte_outside_rules_is_identity);
    RUN_TEST(test_REQ_001_10_utf8_lowercase_acute_vowels);
    RUN_TEST(test_REQ_001_10_utf8_uppercase_acute_vowels);
    RUN_TEST(test_REQ_001_10_utf8_inside_words_shrinks_length);
    RUN_TEST(test_REQ_001_10_c3_at_end_unchanged);
    RUN_TEST(test_REQ_001_10_c3_c3_a1_keeps_first_c3);
    RUN_TEST(test_REQ_001_10_enye_and_other_utf8_unchanged);
    RUN_TEST(test_REQ_001_10_latin1_single_byte_unchanged);
    RUN_TEST(test_REQ_001_10_lone_continuation_bytes_unchanged);
    RUN_TEST(test_REQ_001_10_zero_length);
    RUN_TEST(test_REQ_001_10_does_not_touch_bytes_past_len);
    RUN_TEST(test_REQ_001_10_split_sequence_at_len_boundary);
    RUN_TEST(test_NFR_001_4_max_line_all_accents);
    return UNITY_END();
}
