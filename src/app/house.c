#include "house.h"

/* La cuenta se guarda en un uint8_t y k*HOUSE_TICK_MS debe caber en 32 bits. */
_Static_assert((HOUSE_WINDOW_TICKS >= 1U) && (HOUSE_WINDOW_TICKS <= 255U),
               "HOUSE_WINDOW_TICKS debe estar en 1..255");
_Static_assert(HOUSE_TICK_MS >= 1U, "HOUSE_TICK_MS debe ser >= 1");
_Static_assert((uint64_t)HOUSE_TICK_MS * HOUSE_WINDOW_TICKS <= 0x7FFFFFFFULL,
               "la ventana no cabe en la aritmética modular de 32 bits");

/* Textos exactos del protocolo (FEAT-001, confirmados por el usuario). */
static const char TXT_OK_PREFIX[]       = "ok ";
static const char TXT_CUENTA_PREFIX[]   = "cuenta ";
static const char TXT_LISTO[]           = "listo";
static const char TXT_BLOCKED[]         = "Error bloque inminente";
static const char TXT_FREED[]           = "Liberado";
static const char TXT_NOT_OCCUPIED[]    = "err sin ocupacion";
static const char TXT_OCUPADO_USAGE[]   = "err uso: ocupado <cocina|sala|comedor>";
static const char TXT_UNKNOWN_ROOM[]    = "err habitacion desconocida: ";
static const char TXT_FREE_USAGE[]      = "err uso: free";
static const char TXT_UNKNOWN_CMD[]     = "err comando desconocido: ";

/* Constructor de líneas acotado a HOUSE_LINE_MAX: nunca desborda (trunca). */
typedef struct {
    char   text[HOUSE_LINE_MAX + 1U];
    size_t len;
} line_buf_t;

static void lb_init(line_buf_t *lb)
{
    lb->len     = 0U;
    lb->text[0] = '\0';
}

/* Añade como mucho max bytes de s (hasta su NUL). */
static void lb_append_n(line_buf_t *lb, const char *s, size_t max)
{
    for (size_t i = 0U; (i < max) && (s[i] != '\0') && (lb->len < HOUSE_LINE_MAX); i++) {
        lb->text[lb->len] = s[i];
        lb->len++;
    }
    lb->text[lb->len] = '\0';
}

static void lb_append(line_buf_t *lb, const char *s)
{
    lb_append_n(lb, s, HOUSE_LINE_MAX);
}

/* Decimal sin ceros a la izquierda (sin printf, ADR-06). */
static void lb_append_u32(line_buf_t *lb, uint32_t v)
{
    char   digits[10];
    size_t n = 0U;

    do {
        digits[n] = (char)('0' + (int)(v % 10U));
        n++;
        v /= 10U;
    } while ((v != 0U) && (n < sizeof digits));

    while (n > 0U) {
        n--;
        lb_append_n(lb, &digits[n], 1U);
    }
}

static void emit(const house_t *h, const char *text)
{
    h->io.write_line(h->io.ctx, text);
}

/* arg se acota a CMD_ARG_MAX aunque no llegue terminado en NUL. */
static void emit_with_arg(const house_t *h, const char *prefix, const char *arg)
{
    line_buf_t lb;
    lb_init(&lb);
    lb_append(&lb, prefix);
    lb_append_n(&lb, arg, CMD_ARG_MAX);
    emit(h, lb.text);
}

static void emit_count(const house_t *h, uint32_t k)
{
    line_buf_t lb;
    lb_init(&lb);
    lb_append(&lb, TXT_CUENTA_PREFIX);
    lb_append_u32(&lb, k);
    emit(h, lb.text);
}

/* Libera la habitación: el LED cambia antes de encolar el texto. */
static void release_room(house_t *h)
{
    h->io.show_room(h->io.ctx, ROOM_NONE);
    h->room  = ROOM_NONE;
    h->state = HOUSE_IDLE;
    h->count = 0U;
    emit(h, TXT_FREED);
}

static void occupy_room(house_t *h, room_t room, uint32_t now_ms)
{
    h->io.show_room(h->io.ctx, room);
    h->room            = room;
    h->state           = HOUSE_WINDOW;
    h->window_start_ms = now_ms;
    h->count           = 0U;
    emit_with_arg(h, TXT_OK_PREFIX, room_name(room));
}

void house_init(house_t *h, const house_io_t *io)
{
    h->state           = HOUSE_IDLE;
    h->room            = ROOM_NONE;
    h->window_start_ms = 0U;
    h->count           = 0U;
    h->io              = *io;
}

void house_tick(house_t *h, uint32_t now_ms)
{
    if (h->state != HOUSE_WINDOW) {
        return;
    }

    /* Plazos absolutos desde el inicio de la ventana (ADR-02): ni la latencia
     * del lazo ni la transmisión se acumulan. Si vencieron varios plazos, se
     * emiten todos en orden, sin saltar números. */
    const uint32_t elapsed = (uint32_t)(now_ms - h->window_start_ms);
    while ((h->count < HOUSE_WINDOW_TICKS) &&
           (elapsed >= ((uint32_t)h->count + 1U) * HOUSE_TICK_MS)) {
        h->count++;
        emit_count(h, h->count);
        if (h->count >= HOUSE_WINDOW_TICKS) {
            /* Fin de la ventana: "listo" justo detrás y el LED se mantiene (REQ-001-06). */
            emit(h, TXT_LISTO);
            h->state = HOUSE_IDLE;
        }
    }
}

void house_on_command(house_t *h, const command_t *cmd, uint32_t now_ms)
{
    house_tick(h, now_ms);

    if (cmd->kind == CMD_EMPTY) {
        return;
    }

    if (h->state == HOUSE_WINDOW) {
        /* Solo "free" exacto atraviesa la ventana; todo lo demás se descarta
         * sin quedar en cola (REQ-001-05, S-8). Con ventana activa siempre hay
         * habitación ocupada. */
        if (cmd->kind == CMD_FREE) {
            release_room(h);
        } else {
            emit(h, TXT_BLOCKED);
        }
        return;
    }

    switch (cmd->kind) {
    case CMD_OCUPADO:
        if (cmd->room != ROOM_NONE) {
            occupy_room(h, cmd->room, now_ms);
        } else {
            /* No debería ocurrir: command_parse garantiza room válida. */
            emit(h, TXT_OCUPADO_USAGE);
        }
        break;
    case CMD_FREE:
        if (h->room != ROOM_NONE) {
            release_room(h);
        } else {
            emit(h, TXT_NOT_OCCUPIED);   /* S-7 */
        }
        break;
    case CMD_ERR_OCUPADO_USAGE:
        emit(h, TXT_OCUPADO_USAGE);
        break;
    case CMD_ERR_UNKNOWN_ROOM:
        emit_with_arg(h, TXT_UNKNOWN_ROOM, cmd->arg);
        break;
    case CMD_ERR_FREE_USAGE:
        emit(h, TXT_FREE_USAGE);   /* S-8 */
        break;
    case CMD_ERR_UNKNOWN_CMD:
    default:
        emit_with_arg(h, TXT_UNKNOWN_CMD, cmd->arg);
        break;
    }
}

house_state_t house_state(const house_t *h)
{
    return h->state;
}

room_t house_room(const house_t *h)
{
    return h->room;
}

uint8_t house_count(const house_t *h)
{
    return h->count;
}
