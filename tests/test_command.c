/*
 * Unit tests de src/app/command (parser de comandos).
 *
 * Contrato (DES-001, command.h; FEAT-001 REQ-001-02, -07, -09, -10, NFR-001-4):
 *  - normaliza (text_norm), separa por ' ' y '\t' en cualquier cantidad;
 *  - 0 palabras -> CMD_EMPTY (también si too_long);
 *  - too_long -> CMD_ERR_UNKNOWN_CMD con arg = 1.ª palabra (nunca se ejecuta);
 *  - "ocupado" + 1 palabra -> CMD_OCUPADO / CMD_ERR_UNKNOWN_ROOM (arg = 2.ª);
 *    otro número de palabras -> CMD_ERR_OCUPADO_USAGE;
 *  - "free" solo -> CMD_FREE; con argumentos -> CMD_ERR_FREE_USAGE;
 *  - resto -> CMD_ERR_UNKNOWN_CMD con arg = 1.ª palabra;
 *  - arg normalizado, NUL-terminado y truncado a CMD_ARG_MAX (O-1).
 *
 * Cada línea se pasa en una copia del heap del tamaño exacto (sin NUL) para que
 * ASan detecte lecturas más allá de len, y se comprueba que no se modifica.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "app/command.h"
#include "app/rooms.h"
#include "unity.h"

static command_t s_cmd;

void setUp(void)
{
    /* Basura en out: command_parse debe inicializarlo por completo. */
    memset(&s_cmd, 0xA5, sizeof s_cmd);
}

void tearDown(void)
{
}

static void parse_n(const char *line, size_t len, bool too_long)
{
    char *copy = (char *)malloc(len > 0U ? len : 1U);
    char *orig = (char *)malloc(len > 0U ? len : 1U);
    TEST_ASSERT_NOT_NULL(copy);
    TEST_ASSERT_NOT_NULL(orig);
    if (len > 0U) {
        memcpy(copy, line, len);
        memcpy(orig, line, len);
    }
    memset(&s_cmd, 0xA5, sizeof s_cmd);
    command_parse(copy, len, too_long, &s_cmd);
    if (len > 0U) {
        TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(orig, copy, len,
            "command_parse no debe modificar la línea de entrada");
    }
    free(copy);
    free(orig);

    /* Post: arg siempre NUL-terminado dentro de CMD_ARG_MAX + 1. */
    TEST_ASSERT_NOT_NULL_MESSAGE(memchr(s_cmd.arg, '\0', sizeof s_cmd.arg),
        "O-1: arg debe quedar NUL-terminado dentro de CMD_ARG_MAX + 1 bytes");
}

#define PARSE(s) parse_n((s), sizeof(s) - 1U, false)

static void expect(cmd_kind_t kind, const char *msg)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(kind, s_cmd.kind, msg);
}

static void expect_ocupado(room_t room, const char *msg)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(CMD_OCUPADO, s_cmd.kind, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(room, s_cmd.room, msg);
}

static void expect_arg(cmd_kind_t kind, const char *arg, const char *msg)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(kind, s_cmd.kind, msg);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(arg, s_cmd.arg, msg);
}

/* ---------- REQ-001-02: ocupado <habitación> ---------- */

static void test_REQ_001_02_ocupado_cocina(void)
{
    PARSE("ocupado cocina");
    expect_ocupado(ROOM_COCINA, "REQ-001-02: 'ocupado cocina' -> CMD_OCUPADO cocina");
}

static void test_REQ_001_02_ocupado_sala_extra_spaces_and_uppercase(void)
{
    PARSE("OCUPADO   Sala  ");
    expect_ocupado(ROOM_SALA, "REQ-001-02: 'OCUPADO   Sala  ' -> CMD_OCUPADO sala");
}

static void test_REQ_001_02_ocupado_comedor_mixed_case(void)
{
    PARSE("Ocupado COMEDOR");
    expect_ocupado(ROOM_COMEDOR, "REQ-001-02: 'Ocupado COMEDOR' -> CMD_OCUPADO comedor");
}

static void test_REQ_001_02_leading_spaces_and_tabs(void)
{
    PARSE(" \t  ocupado\t\tcocina \t ");
    expect_ocupado(ROOM_COCINA, "REQ-001-02: espacios/tabs al principio, entre y al final");
    PARSE("\tocupado\tsala\t");
    expect_ocupado(ROOM_SALA, "REQ-001-02: solo tabulaciones como separador");
}

static void test_REQ_001_02_ocupado_without_room_is_usage_error(void)
{
    PARSE("ocupado");
    expect(CMD_ERR_OCUPADO_USAGE, "REQ-001-02: 'ocupado' sin habitación -> error de uso");
    PARSE("  OCUPADO  \t ");
    expect(CMD_ERR_OCUPADO_USAGE, "REQ-001-02: 'ocupado' con solo blancos -> error de uso");
}

static void test_REQ_001_02_ocupado_two_args_is_usage_error(void)
{
    PARSE("ocupado sala cocina");
    expect(CMD_ERR_OCUPADO_USAGE, "REQ-001-02: 'ocupado' con 2 argumentos -> error de uso");
    PARSE("ocupado cocina x y z");
    expect(CMD_ERR_OCUPADO_USAGE, "REQ-001-02: 'ocupado' con 4 argumentos -> error de uso");
    PARSE("ocupado garaje sala");
    expect(CMD_ERR_OCUPADO_USAGE,
        "REQ-001-02: 2 argumentos es error de uso aunque el primero no sea habitación");
}

static void test_REQ_001_02_unknown_room(void)
{
    PARSE("ocupado garaje");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "garaje", "REQ-001-02: 'ocupado garaje' -> habitación desconocida");
}

static void test_REQ_001_02_room_must_match_exactly(void)
{
    PARSE("ocupado coc");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "coc", "REQ-001-02: prefijo de habitación no vale");
    PARSE("ocupado cocinas");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "cocinas", "REQ-001-02: habitación con sufijo no vale");
    PARSE("ocupado salas");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "salas", "REQ-001-02: 'salas' no es 'sala'");
}

static void test_REQ_001_02_command_word_must_match_exactly(void)
{
    PARSE("ocupadococina");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "ocupadococina", "REQ-001-02: sin separador no es 'ocupado'");
    PARSE("ocupad cocina");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "ocupad", "REQ-001-02: 'ocupad' no es 'ocupado'");
    PARSE("ocupados cocina");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "ocupados", "REQ-001-02: 'ocupados' no es 'ocupado'");
    PARSE("cocina");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "cocina", "REQ-001-02: la habitación sola no es un comando");
}

static void test_REQ_001_02_line_of_exactly_64_bytes_is_valid(void)
{
    /* "ocupado" + 53 espacios + "sala" = 64 bytes: no es demasiado larga. */
    char line[64];
    memset(line, ' ', sizeof line);
    memcpy(line, "ocupado", 7U);
    memcpy(&line[60], "sala", 4U);
    parse_n(line, sizeof line, false);
    expect_ocupado(ROOM_SALA, "REQ-001-02 / S-5: una línea de 64 bytes es válida");
}

/* ---------- REQ-001-07: comandos no reconocidos ---------- */

static void test_REQ_001_07_led_r_1_is_unknown_command(void)
{
    PARSE("led r 1");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "led", "REQ-001-07: 'led r 1' -> comando desconocido 'led'");
}

static void test_REQ_001_07_reference_commands_not_implemented(void)
{
    static const char *const words[] = { "led", "btn", "adc", "i2c", "ping", "ver", "help", "hola" };
    for (unsigned i = 0U; i < sizeof words / sizeof words[0]; i++) {
        parse_n(words[i], strlen(words[i]), false);
        expect_arg(CMD_ERR_UNKNOWN_CMD, words[i],
            "REQ-001-07: los comandos de la referencia no existen en este proyecto");
    }
}

static void test_REQ_001_07_unknown_word_is_normalized(void)
{
    PARSE("  HOLA mundo");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "hola", "REQ-001-07/-10: arg es la 1.ª palabra normalizada");
    PARSE("H\xC3\x93LA");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "hola", "REQ-001-10: arg sin tildes");
}

static void test_REQ_001_07_empty_and_blank_lines(void)
{
    parse_n("", 0U, false);
    expect(CMD_EMPTY, "REQ-001-07: línea vacía -> CMD_EMPTY");
    PARSE("     ");
    expect(CMD_EMPTY, "REQ-001-07: solo espacios -> CMD_EMPTY");
    PARSE("\t \t");
    expect(CMD_EMPTY, "REQ-001-07: solo espacios y tabs -> CMD_EMPTY");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", s_cmd.arg, "REQ-001-07: CMD_EMPTY no lleva argumento");
}

/* ---------- REQ-001-09: free ---------- */

static void test_REQ_001_09_free_variants(void)
{
    PARSE("free");
    expect(CMD_FREE, "REQ-001-09: 'free' -> CMD_FREE");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", s_cmd.arg, "REQ-001-09: CMD_FREE no lleva argumento");
    PARSE("FREE");
    expect(CMD_FREE, "REQ-001-09: 'FREE' -> CMD_FREE");
    PARSE("Free");
    expect(CMD_FREE, "REQ-001-09: 'Free' -> CMD_FREE");
    PARSE("  free  ");
    expect(CMD_FREE, "REQ-001-09: espacios al principio y al final tolerados");
    PARSE("\tfree\t");
    expect(CMD_FREE, "REQ-001-09: tabs al principio y al final tolerados");
}

static void test_REQ_001_09_free_with_args_is_usage_error(void)
{
    PARSE("free cocina");
    expect(CMD_ERR_FREE_USAGE, "REQ-001-09 (S-8): 'free cocina' -> error de uso");
    PARSE("FREE  x y");
    expect(CMD_ERR_FREE_USAGE, "REQ-001-09 (S-8): 'free' con 2 argumentos -> error de uso");
}

static void test_REQ_001_09_free_word_must_match_exactly(void)
{
    PARSE("freee");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "freee", "REQ-001-09: 'freee' no es 'free'");
    PARSE("fre");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "fre", "REQ-001-09: 'fre' no es 'free'");
    PARSE("freecocina");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "freecocina", "REQ-001-09: sin separador no es 'free'");
}

/* ---------- REQ-001-10: mayúsculas y tildes ---------- */

static void test_REQ_001_10_ocupado_sala_utf8(void)
{
    PARSE("ocupado s\xC3\xA1la");
    expect_ocupado(ROOM_SALA, "REQ-001-10: 'ocupado sála' (UTF-8) -> sala");
}

static void test_REQ_001_10_ocupado_cocina_uppercase_utf8(void)
{
    PARSE("OCUPADO COC\xC3\x8DNA");
    expect_ocupado(ROOM_COCINA, "REQ-001-10: 'OCUPADO COCÍNA' (UTF-8) -> cocina");
}

static void test_REQ_001_10_accents_on_command_word(void)
{
    PARSE("\xC3\x93" "CUP\xC3\x81" "DO c\xC3\xB3m\xC3\xA9" "d\xC3\xB3r");
    expect_ocupado(ROOM_COMEDOR, "REQ-001-10: 'ÓCUPÁDO cómédór' -> ocupado comedor");
}

static void test_REQ_001_10_free_with_accents(void)
{
    PARSE("fr\xC3\xA9\xC3\xA9");
    expect(CMD_FREE, "REQ-001-10: 'fréé' (UTF-8) -> CMD_FREE");
    PARSE("FR\xC3\x89\xC3\x89");
    expect(CMD_FREE, "REQ-001-10: 'FRÉÉ' (UTF-8) -> CMD_FREE");
}

static void test_REQ_001_10_latin1_does_not_match(void)
{
    PARSE("ocupado sal\xE1");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "sal\xE1",
        "REQ-001-10: 'sal' + Latin-1 E1 no es 'sala'; arg tal cual (no hay tilde UTF-8)");
}

static void test_REQ_001_10_enye_does_not_match(void)
{
    PARSE("ocupado ba\xC3\xB1o");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "ba\xC3\xB1o", "REQ-001-10: 'baño' no se transforma");
}

static void test_REQ_001_10_unknown_room_arg_is_normalized(void)
{
    PARSE("ocupado GAR\xC3\x81JE");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "garaje", "REQ-001-10: arg de habitación normalizado");
}

static void test_REQ_001_10_utf8_split_by_space_not_combined(void)
{
    /* "sal" C3 + espacio + A1: la C3 no va seguida de vocal; no se combina. */
    PARSE("ocupado sal\xC3 \xA1");
    expect(CMD_ERR_OCUPADO_USAGE, "REQ-001-10: una C3 separada de A1 por un espacio no es 'á'");
}

/* ---------- NFR-001-4 / O-1: líneas largas y argumentos largos ---------- */

static void test_NFR_001_4_too_long_line_is_never_executed(void)
{
    char line[64];
    memset(line, ' ', sizeof line);
    memcpy(line, "ocupado cocina", 14U);
    parse_n(line, sizeof line, true);
    expect_arg(CMD_ERR_UNKNOWN_CMD, "ocupado",
        "NFR-001-4: una línea > 64 B nunca se ejecuta; arg = 1.ª palabra");
}

static void test_NFR_001_4_too_long_free_with_spaces(void)
{
    /* O-1: 'free' + 70 espacios llega como 64 bytes con too_long. */
    char line[64];
    memset(line, ' ', sizeof line);
    memcpy(line, "free", 4U);
    parse_n(line, sizeof line, true);
    expect_arg(CMD_ERR_UNKNOWN_CMD, "free", "O-1: 'free' + 70 espacios es una línea inválida");
}

static void test_NFR_001_4_too_long_blank_line_is_empty(void)
{
    char line[64];
    memset(line, ' ', sizeof line);
    line[10] = '\t';
    parse_n(line, sizeof line, true);
    expect(CMD_EMPTY, "O-1: 64 bytes en blanco con too_long -> CMD_EMPTY (sin respuesta)");
}

static void test_NFR_001_4_too_long_first_word_normalized_and_truncated(void)
{
    /* 64 'X' con too_long: arg = 1.ª palabra normalizada, truncada a 32. */
    char line[64];
    memset(line, 'X', sizeof line);
    parse_n(line, sizeof line, true);
    expect_arg(CMD_ERR_UNKNOWN_CMD, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx",
        "NFR-001-4 / O-1: arg truncado a CMD_ARG_MAX y normalizado");
    TEST_ASSERT_EQUAL_UINT32(CMD_ARG_MAX, (uint32_t)strlen(s_cmd.arg));
}

static void test_NFR_001_4_too_long_with_leading_blanks(void)
{
    char line[64];
    memset(line, ' ', sizeof line);
    memcpy(&line[50], "HOLA", 4U);
    parse_n(line, sizeof line, true);
    expect_arg(CMD_ERR_UNKNOWN_CMD, "hola", "NFR-001-4: 1.ª palabra tras blancos, línea larga");
}

static void test_NFR_001_4_long_unknown_command_arg_truncated(void)
{
    PARSE("abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGH");
    expect_arg(CMD_ERR_UNKNOWN_CMD, "abcdefghijklmnopqrstuvwxyz012345",
        "O-1: arg de comando desconocido truncado a 32 bytes");
}

static void test_NFR_001_4_long_unknown_room_arg_truncated(void)
{
    PARSE("ocupado ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcd");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "abcdefghijklmnopqrstuvwxyz012345",
        "O-1: arg de habitación desconocida truncado a 32 bytes");
}

static void test_NFR_001_4_arg_of_exactly_32_bytes(void)
{
    PARSE("ocupado 0123456789abcdef0123456789ABCDEF");
    expect_arg(CMD_ERR_UNKNOWN_ROOM, "0123456789abcdef0123456789abcdef",
        "O-1: un arg de 32 bytes se repite completo");
}

static void test_NFR_001_4_arg_truncated_after_normalization(void)
{
    /* 31 'Á' UTF-8 (62 B) + "BC" = 64 B -> normalizada: 31 'a' + "bc" (33 B)
     * -> arg = 31 'a' + 'b' (32 B). */
    char line[64];
    size_t n = 0U;
    for (unsigned i = 0U; i < 31U; i++) {
        line[n++] = (char)0xC3;
        line[n++] = (char)0x81;
    }
    line[n++] = 'B';
    line[n++] = 'C';
    parse_n(line, n, false);
    expect_arg(CMD_ERR_UNKNOWN_CMD, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab",
        "O-1 / REQ-001-10: el truncado a 32 se aplica a la palabra ya normalizada");
}

static void test_NFR_001_4_binary_garbage_does_not_crash(void)
{
    char line[64];
    for (unsigned seed = 0U; seed < 200U; seed++) {
        uint32_t x = seed * 2654435761u + 1U;
        size_t n = (size_t)(x % 65U);
        for (size_t i = 0U; i < n; i++) {
            x = x * 1103515245u + 12345u;
            line[i] = (char)(x >> 16);
        }
        parse_n(line, n, (seed & 1U) != 0U);
        TEST_ASSERT_TRUE_MESSAGE(s_cmd.kind <= CMD_ERR_UNKNOWN_CMD,
            "NFR-001-4: kind fuera del enum con bytes arbitrarios");
        TEST_ASSERT_TRUE_MESSAGE(strlen(s_cmd.arg) <= CMD_ARG_MAX,
            "NFR-001-4: arg más largo que CMD_ARG_MAX");
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_REQ_001_02_ocupado_cocina);
    RUN_TEST(test_REQ_001_02_ocupado_sala_extra_spaces_and_uppercase);
    RUN_TEST(test_REQ_001_02_ocupado_comedor_mixed_case);
    RUN_TEST(test_REQ_001_02_leading_spaces_and_tabs);
    RUN_TEST(test_REQ_001_02_ocupado_without_room_is_usage_error);
    RUN_TEST(test_REQ_001_02_ocupado_two_args_is_usage_error);
    RUN_TEST(test_REQ_001_02_unknown_room);
    RUN_TEST(test_REQ_001_02_room_must_match_exactly);
    RUN_TEST(test_REQ_001_02_command_word_must_match_exactly);
    RUN_TEST(test_REQ_001_02_line_of_exactly_64_bytes_is_valid);
    RUN_TEST(test_REQ_001_07_led_r_1_is_unknown_command);
    RUN_TEST(test_REQ_001_07_reference_commands_not_implemented);
    RUN_TEST(test_REQ_001_07_unknown_word_is_normalized);
    RUN_TEST(test_REQ_001_07_empty_and_blank_lines);
    RUN_TEST(test_REQ_001_09_free_variants);
    RUN_TEST(test_REQ_001_09_free_with_args_is_usage_error);
    RUN_TEST(test_REQ_001_09_free_word_must_match_exactly);
    RUN_TEST(test_REQ_001_10_ocupado_sala_utf8);
    RUN_TEST(test_REQ_001_10_ocupado_cocina_uppercase_utf8);
    RUN_TEST(test_REQ_001_10_accents_on_command_word);
    RUN_TEST(test_REQ_001_10_free_with_accents);
    RUN_TEST(test_REQ_001_10_latin1_does_not_match);
    RUN_TEST(test_REQ_001_10_enye_does_not_match);
    RUN_TEST(test_REQ_001_10_unknown_room_arg_is_normalized);
    RUN_TEST(test_REQ_001_10_utf8_split_by_space_not_combined);
    RUN_TEST(test_NFR_001_4_too_long_line_is_never_executed);
    RUN_TEST(test_NFR_001_4_too_long_free_with_spaces);
    RUN_TEST(test_NFR_001_4_too_long_blank_line_is_empty);
    RUN_TEST(test_NFR_001_4_too_long_first_word_normalized_and_truncated);
    RUN_TEST(test_NFR_001_4_too_long_with_leading_blanks);
    RUN_TEST(test_NFR_001_4_long_unknown_command_arg_truncated);
    RUN_TEST(test_NFR_001_4_long_unknown_room_arg_truncated);
    RUN_TEST(test_NFR_001_4_arg_of_exactly_32_bytes);
    RUN_TEST(test_NFR_001_4_arg_truncated_after_normalization);
    RUN_TEST(test_NFR_001_4_binary_garbage_does_not_crash);
    return UNITY_END();
}
