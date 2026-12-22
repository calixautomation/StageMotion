#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    char data[32];
    unsigned used;
    bool invalid;
} Line;

/* A broken frame stays invalid through its delimiter. */
static inline const char *consume(Line *line, uint16_t ch)
{
    if (ch != '\r' && ch != '\n') {
        if (ch < 32 || ch > 126 || line->used >= sizeof line->data - 1)
            line->invalid = true;
        else
            line->data[line->used++] = (char)ch;
        return NULL;
    }
    line->data[line->used] = 0;
    const char *reply = NULL;
    if (line->invalid)
        reply = "ERR FRAME\r\n";
    else if (!strcmp(line->data, "PING"))
        reply = "PONG\r\n";
    else if (!strcmp(line->data, "SYS.STATUS"))
        reply = "OK CLK=170000000 MOTION=OFF\r\n";
    else if (line->used)
        reply = "ERR COMMAND\r\n";
    line->used = 0;
    line->invalid = false;
    return reply;
}
