#include "rooms.h"

#include <string.h>

typedef struct {
    room_t      room;
    const char *name;
    size_t      name_len;
    led_color_t led;
} room_entry_t;

#define ROOM_ENTRY(r, s, c) { (r), (s), sizeof(s) - 1U, (c) }

static const room_entry_t s_rooms[] = {
    ROOM_ENTRY(ROOM_COCINA,  "cocina",  LED_COLOR_RED),
    ROOM_ENTRY(ROOM_SALA,    "sala",    LED_COLOR_BLUE),
    ROOM_ENTRY(ROOM_COMEDOR, "comedor", LED_COLOR_GREEN),
};

#define ROOM_COUNT (sizeof s_rooms / sizeof s_rooms[0])

static const room_entry_t *find_entry(room_t room)
{
    for (size_t i = 0U; i < ROOM_COUNT; i++) {
        if (s_rooms[i].room == room) {
            return &s_rooms[i];
        }
    }
    return NULL;
}

const char *room_name(room_t room)
{
    const room_entry_t *e = find_entry(room);
    return (e != NULL) ? e->name : "";
}

led_color_t room_led(room_t room)
{
    const room_entry_t *e = find_entry(room);
    return (e != NULL) ? e->led : LED_COLOR_COUNT;
}

room_t room_from_word(const char *word, size_t len)
{
    if (word == NULL) {
        return ROOM_NONE;
    }
    for (size_t i = 0U; i < ROOM_COUNT; i++) {
        if ((s_rooms[i].name_len == len) && (memcmp(s_rooms[i].name, word, len) == 0)) {
            return s_rooms[i].room;
        }
    }
    return ROOM_NONE;
}
