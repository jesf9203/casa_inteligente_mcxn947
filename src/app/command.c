#include "command.h"

#include <string.h>

#include "line_reader.h"
#include "text_norm.h"

/* Búfer local del tamaño máximo de una línea (S-5). */
#define CMD_LINE_MAX LINE_READER_MAX_LEN

typedef struct {
    const char *start;
    size_t      len;
} word_t;

static bool is_blank(char c)
{
    return (c == ' ') || (c == '\t');
}

static bool word_equals(const word_t *w, const char *lit)
{
    const size_t n = strlen(lit);
    return (w->len == n) && (memcmp(w->start, lit, n) == 0);
}

/* Copia la palabra a out->arg, truncada a CMD_ARG_MAX y terminada en NUL (O-1). */
static void set_arg(command_t *out, const word_t *w)
{
    const size_t n = (w->len < CMD_ARG_MAX) ? w->len : CMD_ARG_MAX;
    memcpy(out->arg, w->start, n);
    out->arg[n] = '\0';
}

void command_parse(const char *line, size_t len, bool too_long, command_t *out)
{
    char   buf[CMD_LINE_MAX];
    word_t words[2] = { { NULL, 0U }, { NULL, 0U } };
    size_t nwords = 0U;   /* total de palabras; solo se guardan las 2 primeras */

    memset(out, 0, sizeof *out);
    out->kind = CMD_EMPTY;
    out->room = ROOM_NONE;

    /* 1. Copia acotada (line_reader nunca da más de 64 B, pero no se confía). */
    if ((line == NULL) || (len > CMD_LINE_MAX)) {
        len = (line == NULL) ? 0U : CMD_LINE_MAX;
    }
    if (len > 0U) {
        memcpy(buf, line, len);
    }
    len = text_norm(buf, len);

    /* 2. Separación en palabras por espacios y tabuladores. */
    size_t i = 0U;
    while (i < len) {
        while ((i < len) && is_blank(buf[i])) {
            i++;
        }
        if (i >= len) {
            break;
        }
        const size_t start = i;
        while ((i < len) && !is_blank(buf[i])) {
            i++;
        }
        if (nwords < 2U) {
            words[nwords].start = &buf[start];
            words[nwords].len   = i - start;
        }
        nwords++;
    }

    /* 3. Línea vacía o solo con blancos: sin respuesta. */
    if (nwords == 0U) {
        return;
    }

    /* 4. Línea de más de 64 B: nunca se ejecuta, aunque empiece por un comando válido. */
    if (too_long) {
        out->kind = CMD_ERR_UNKNOWN_CMD;
        set_arg(out, &words[0]);
        return;
    }

    /* 5. ocupado <habitación> */
    if (word_equals(&words[0], "ocupado")) {
        if (nwords != 2U) {
            out->kind = CMD_ERR_OCUPADO_USAGE;
            return;
        }
        const room_t room = room_from_word(words[1].start, words[1].len);
        if (room == ROOM_NONE) {
            out->kind = CMD_ERR_UNKNOWN_ROOM;
            set_arg(out, &words[1]);
        } else {
            out->kind = CMD_OCUPADO;
            out->room = room;
        }
        return;
    }

    /* 6. free (sin argumentos) */
    if (word_equals(&words[0], "free")) {
        out->kind = (nwords == 1U) ? CMD_FREE : CMD_ERR_FREE_USAGE;
        return;
    }

    /* 7. Cualquier otra palabra. */
    out->kind = CMD_ERR_UNKNOWN_CMD;
    set_arg(out, &words[0]);
}
