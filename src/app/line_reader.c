#include "line_reader.h"

static void start_new_line(line_reader_t *lr)
{
    lr->len      = 0U;
    lr->overflow = false;
    lr->complete = false;
}

void line_reader_init(line_reader_t *lr)
{
    start_new_line(lr);
    lr->last_was_cr = false;
}

line_status_t line_reader_feed(line_reader_t *lr, uint8_t byte)
{
    /* La línea anterior solo debía seguir disponible hasta esta llamada. */
    if (lr->complete) {
        start_new_line(lr);
    }

    if (byte == 0x00U) {
        /* Un break o un NUL del terminal no forma parte de ningún comando. */
        return LINE_NONE;
    }

    if ((byte == (uint8_t)'\n') && lr->last_was_cr) {
        /* Segunda mitad de "\r\n": la línea ya se entregó con el '\r'. */
        lr->last_was_cr = false;
        return LINE_NONE;
    }

    lr->last_was_cr = (byte == (uint8_t)'\r');

    if ((byte == (uint8_t)'\r') || (byte == (uint8_t)'\n')) {
        lr->complete = true;
        return lr->overflow ? LINE_TOO_LONG : LINE_READY;
    }

    if (lr->len < LINE_READER_MAX_LEN) {
        lr->buf[lr->len] = (char)byte;
        lr->len++;
    } else {
        lr->overflow = true;
    }
    return LINE_NONE;
}

const char *line_reader_line(const line_reader_t *lr, size_t *len)
{
    *len = (size_t)lr->len;
    return lr->buf;
}
