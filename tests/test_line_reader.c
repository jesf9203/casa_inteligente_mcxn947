/*
 * Unit tests de src/app/line_reader (fin de línea y líneas largas).
 *
 * Contrato (FEAT-001, protocolo de consola; DES-001, line_reader.h):
 *  - '\r', '\n' o "\r\n" = un fin de línea ("\r\n" cuenta como UNO).
 *  - "\n\r" = dos fines de línea (el segundo da una línea vacía, O-3).
 *  - 0x00 se descarta ("\r\0\n" sigue siendo un único fin de línea).
 *  - Línea de <= 64 bytes -> LINE_READY; > 64 -> LINE_TOO_LONG, solo se guardan
 *    los primeros 64 y nunca se desborda el búfer (NFR-001-4, S-5).
 *  - Tras LINE_READY / LINE_TOO_LONG, el siguiente feed empieza otra línea.
 *
 * Cubre REQ-001-02 (fines de línea del comando) y NFR-001-4.
 */
#include <stdint.h>
#include <string.h>

#include "app/line_reader.h"
#include "unity.h"

/* Centinelas alrededor del lector para detectar escrituras fuera de rango
 * también sin ASan (MinGW no lo trae). */
#define GUARD_LEN  32U
#define GUARD_BYTE 0x5AU

static struct {
    uint8_t       pre[GUARD_LEN];
    line_reader_t lr;
    uint8_t       post[GUARD_LEN];
} s_box;

#define LR (&s_box.lr)

void setUp(void)
{
    memset(&s_box, GUARD_BYTE, sizeof s_box);
    line_reader_init(LR);
}

void tearDown(void)
{
    for (unsigned i = 0U; i < GUARD_LEN; i++) {
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(GUARD_BYTE, s_box.pre[i],
            "NFR-001-4: line_reader escribió antes del line_reader_t");
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(GUARD_BYTE, s_box.post[i],
            "NFR-001-4: line_reader escribió después del line_reader_t");
    }
}

/* Alimenta n bytes; todos menos el último deben dar LINE_NONE. Devuelve el
 * estado del último. */
static line_status_t feed_bytes(const char *bytes, size_t n)
{
    line_status_t st = LINE_NONE;
    for (size_t i = 0U; i < n; i++) {
        st = line_reader_feed(LR, (uint8_t)bytes[i]);
        if (i + 1U < n) {
            TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_NONE, st,
                "line_reader terminó la línea antes del fin de línea");
        }
    }
    return st;
}

static void expect_line(const char *exp, size_t exp_len, const char *msg)
{
    size_t len = 999U;
    const char *p = line_reader_line(LR, &len);
    TEST_ASSERT_NOT_NULL_MESSAGE(p, msg);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE((uint32_t)exp_len, (uint32_t)len, msg);
    if (exp_len > 0U) {
        TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(exp, p, exp_len, msg);
    }
}

#define FEED(s) feed_bytes((s), sizeof(s) - 1U)

static void test_REQ_001_02_cr_terminates_line(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, FEED("ocupado cocina\r"),
        "REQ-001-02: '\\r' debe terminar la línea");
    expect_line("ocupado cocina", 14U, "REQ-001-02: contenido de la línea con '\\r'");
}

static void test_REQ_001_02_lf_terminates_line(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, FEED("ocupado sala\n"),
        "REQ-001-02: '\\n' debe terminar la línea");
    expect_line("ocupado sala", 12U, "REQ-001-02: contenido de la línea con '\\n'");
}

static void test_REQ_001_02_crlf_is_single_end_of_line(void)
{
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("free\r"));
    expect_line("free", 4U, "REQ-001-02: línea antes de \\r\\n");
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_NONE, line_reader_feed(LR, '\n'),
        "REQ-001-02: el '\\n' de \"\\r\\n\" no debe generar otra línea");
    /* La línea siguiente empieza limpia (sin el '\n' ni restos de "free"). */
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("ocupado comedor\r"));
    expect_line("ocupado comedor", 15U, "REQ-001-02: línea tras \\r\\n");
    TEST_ASSERT_EQUAL_INT(LINE_NONE, line_reader_feed(LR, '\n'));
}

static void test_REQ_001_02_lf_cr_is_two_ends_of_line(void)
{
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("free\n"));
    expect_line("free", 4U, "REQ-001-02: línea antes de \\n\\r");
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, line_reader_feed(LR, '\r'),
        "O-3: \"\\n\\r\" son dos fines de línea (el segundo, línea vacía)");
    expect_line("", 0U, "O-3: la segunda línea de \\n\\r está vacía");
}

static void test_REQ_001_02_cr_cr_is_two_lines(void)
{
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("free\r"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, line_reader_feed(LR, '\r'),
        "REQ-001-02: \"\\r\\r\" son dos fines de línea");
    expect_line("", 0U, "REQ-001-02: la segunda línea de \\r\\r está vacía");
}

static void test_REQ_001_02_lf_lf_is_two_lines(void)
{
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("free\n"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, line_reader_feed(LR, '\n'),
        "REQ-001-02: \"\\n\\n\" son dos fines de línea");
    expect_line("", 0U, "REQ-001-02: la segunda línea de \\n\\n está vacía");
}

static void test_REQ_001_02_crlf_lf_second_lf_is_new_line(void)
{
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("free\r"));
    TEST_ASSERT_EQUAL_INT(LINE_NONE, line_reader_feed(LR, '\n'));
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, line_reader_feed(LR, '\n'),
        "REQ-001-02: en \"\\r\\n\\n\" el segundo '\\n' es otro fin de línea");
    expect_line("", 0U, "REQ-001-02: línea vacía tras \\r\\n\\n");
}

static void test_REQ_001_02_cr_then_text_then_lf(void)
{
    /* El '\n' solo se ignora JUSTO después de '\r'. */
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("free\r"));
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("x\n"));
    expect_line("x", 1U, "REQ-001-02: '\\n' tras texto debe terminar la línea");
}

static void test_REQ_001_02_empty_line(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, line_reader_feed(LR, '\r'),
        "REQ-001-02: una línea vacía es LINE_READY con longitud 0");
    expect_line("", 0U, "REQ-001-02: línea vacía");
}

static void test_REQ_001_02_initial_lf_is_end_of_line(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, line_reader_feed(LR, '\n'),
        "REQ-001-02: un '\\n' inicial (sin '\\r' previo) es un fin de línea");
}

static void test_NFR_001_4_nul_bytes_discarded(void)
{
    static const char in[] = { 'f', '\0', 'r', 'e', '\0', '\0', 'e', '\r' };
    TEST_ASSERT_EQUAL_INT(LINE_READY, feed_bytes(in, sizeof in));
    expect_line("free", 4U, "NFR-001-4: los 0x00 deben descartarse");
}

static void test_NFR_001_4_cr_nul_lf_is_single_end_of_line(void)
{
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("free\r"));
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_NONE, line_reader_feed(LR, 0x00),
        "NFR-001-4: 0x00 no debe generar línea");
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_NONE, line_reader_feed(LR, '\n'),
        "NFR-001-4: \"\\r\\0\\n\" es un único fin de línea");
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("sala\r"));
    expect_line("sala", 4U, "NFR-001-4: línea tras \\r\\0\\n");
}

static void test_NFR_001_4_only_nul_never_completes(void)
{
    for (unsigned i = 0U; i < 200U; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_NONE, line_reader_feed(LR, 0x00),
            "NFR-001-4: un 0x00 no completa ni ocupa la línea");
    }
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED("free\r"));
    expect_line("free", 4U, "NFR-001-4: los 0x00 no ocupan espacio");
}

static void test_NFR_001_4_line_of_64_bytes_is_valid(void)
{
    char in[64];
    memset(in, 'a', sizeof in);
    TEST_ASSERT_EQUAL_INT(LINE_NONE, feed_bytes(in, sizeof in));
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, line_reader_feed(LR, '\r'),
        "NFR-001-4 (S-5): una línea de 64 bytes es válida");
    expect_line(in, 64U, "NFR-001-4: contenido de la línea de 64 bytes");
}

static void test_NFR_001_4_line_of_65_bytes_is_too_long(void)
{
    char in[65];
    for (unsigned i = 0U; i < sizeof in; i++) {
        in[i] = (char)('A' + (i % 26U));
    }
    TEST_ASSERT_EQUAL_INT(LINE_NONE, feed_bytes(in, sizeof in));
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_TOO_LONG, line_reader_feed(LR, '\n'),
        "NFR-001-4 (S-5): una línea de 65 bytes es demasiado larga");
    expect_line(in, 64U, "NFR-001-4: se guardan solo los primeros 64 bytes");
}

static void test_NFR_001_4_line_of_1000_bytes_without_eol(void)
{
    for (unsigned i = 0U; i < 1000U; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_NONE, line_reader_feed(LR, (uint8_t)('0' + (i % 10U))),
            "NFR-001-4: 1000 bytes sin fin de línea no deben completar línea");
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_TOO_LONG, line_reader_feed(LR, '\r'),
        "NFR-001-4: 1000 bytes + \\r -> LINE_TOO_LONG");
    size_t len = 0U;
    const char *p = line_reader_line(LR, &len);
    TEST_ASSERT_EQUAL_UINT32(64U, (uint32_t)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY("0123456789012345678901234567890123456789012345678901234567890123",
                                 p, 64U);
}

static void test_NFR_001_4_recovers_after_too_long_line(void)
{
    for (unsigned i = 0U; i < 100U; i++) {
        (void)line_reader_feed(LR, 'x');
    }
    TEST_ASSERT_EQUAL_INT(LINE_TOO_LONG, line_reader_feed(LR, '\r'));
    TEST_ASSERT_EQUAL_INT(LINE_NONE, line_reader_feed(LR, '\n'));
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, FEED("ocupado sala\r"),
        "NFR-001-4: tras una línea larga, la siguiente vuelve a ser válida");
    expect_line("ocupado sala", 12U, "NFR-001-4: la línea larga no deja restos");
}

static void test_NFR_001_4_too_long_status_via_crlf(void)
{
    for (unsigned i = 0U; i < 70U; i++) {
        (void)line_reader_feed(LR, 'y');
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_TOO_LONG, line_reader_feed(LR, '\r'),
        "NFR-001-4: 70 bytes + \\r -> LINE_TOO_LONG");
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_NONE, line_reader_feed(LR, '\n'),
        "NFR-001-4: el '\\n' de \\r\\n tras una línea larga se ignora");
}

static void test_NFR_001_4_nul_does_not_count_toward_64(void)
{
    /* 64 bytes útiles con 0x00 intercalados siguen siendo una línea válida. */
    for (unsigned i = 0U; i < 64U; i++) {
        (void)line_reader_feed(LR, 'b');
        (void)line_reader_feed(LR, 0x00);
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(LINE_READY, line_reader_feed(LR, '\r'),
        "NFR-001-4: los 0x00 descartados no cuentan para el límite de 64");
}

static void test_NFR_001_4_high_bytes_kept_verbatim(void)
{
    /* line_reader no normaliza: entrega los bytes UTF-8/Latin-1 tal cual. */
    static const char in[] = "s\xC3\xA1la \xE1\xFF\r";
    TEST_ASSERT_EQUAL_INT(LINE_READY, FEED(in));
    expect_line("s\xC3\xA1la \xE1\xFF", 8U, "REQ-001-10: line_reader no altera bytes >= 0x80");
}

static void test_NFR_001_4_many_consecutive_lines(void)
{
    char exp[8];
    for (unsigned i = 0U; i < 500U; i++) {
        exp[0] = 'l';
        exp[1] = (char)('0' + (i % 10U));
        TEST_ASSERT_EQUAL_INT(LINE_NONE, line_reader_feed(LR, (uint8_t)exp[0]));
        TEST_ASSERT_EQUAL_INT(LINE_NONE, line_reader_feed(LR, (uint8_t)exp[1]));
        TEST_ASSERT_EQUAL_INT(LINE_READY, line_reader_feed(LR, (i & 1U) ? '\n' : '\r'));
        expect_line(exp, 2U, "NFR-001-4: ráfaga de líneas cortas");
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_REQ_001_02_cr_terminates_line);
    RUN_TEST(test_REQ_001_02_lf_terminates_line);
    RUN_TEST(test_REQ_001_02_crlf_is_single_end_of_line);
    RUN_TEST(test_REQ_001_02_lf_cr_is_two_ends_of_line);
    RUN_TEST(test_REQ_001_02_cr_cr_is_two_lines);
    RUN_TEST(test_REQ_001_02_lf_lf_is_two_lines);
    RUN_TEST(test_REQ_001_02_crlf_lf_second_lf_is_new_line);
    RUN_TEST(test_REQ_001_02_cr_then_text_then_lf);
    RUN_TEST(test_REQ_001_02_empty_line);
    RUN_TEST(test_REQ_001_02_initial_lf_is_end_of_line);
    RUN_TEST(test_NFR_001_4_nul_bytes_discarded);
    RUN_TEST(test_NFR_001_4_cr_nul_lf_is_single_end_of_line);
    RUN_TEST(test_NFR_001_4_only_nul_never_completes);
    RUN_TEST(test_NFR_001_4_line_of_64_bytes_is_valid);
    RUN_TEST(test_NFR_001_4_line_of_65_bytes_is_too_long);
    RUN_TEST(test_NFR_001_4_line_of_1000_bytes_without_eol);
    RUN_TEST(test_NFR_001_4_recovers_after_too_long_line);
    RUN_TEST(test_NFR_001_4_too_long_status_via_crlf);
    RUN_TEST(test_NFR_001_4_nul_does_not_count_toward_64);
    RUN_TEST(test_NFR_001_4_high_bytes_kept_verbatim);
    RUN_TEST(test_NFR_001_4_many_consecutive_lines);
    return UNITY_END();
}
