#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// Parser state and response buffer for GUI echo frames
typedef struct {
    char data[32];
    unsigned used;
    bool invalid;
    char echo[34];
} Line;

// A broken frame stays invalid through its delimiter
static inline const char *consume(Line *line, uint16_t ch)
{
    if (ch != '\r' && ch != '\n') {
        if (ch < 32 || ch > 126 ||
            line->used >= sizeof line->data - 1) {
            line->invalid = true;
        } else {
            line->data[line->used++] = (char)ch;
        }

        // Continue receiving until GUI terminator arrives
        if (ch != 'Z')
            return NULL;
    }

    line->data[line->used] = '\0';
    const char *reply = NULL;

    if (line->invalid) {
        reply = "ERR FRAME\r\n";
    }
    else if (ch == 'Z') {
        // Echo the complete GUI frame including Z
        memcpy(line->echo, line->data, line->used);

        line->echo[line->used]     = '\r';
        line->echo[line->used + 1] = '\n';
        line->echo[line->used + 2] = '\0';

        reply = line->echo;
    }
    else if (!strcmp(line->data, "PING")) {
        reply = "PONG\r\n";
    }
    else if (!strcmp(line->data, "SYS.STATUS")) {
        reply = "OK CLK=170000000 MOTION=OFF\r\n";
    }
    else if (line->used) {
        reply = "ERR COMMAND\r\n";
    }

    // Reset parser for the next message
    line->used = 0;
    line->invalid = false;

    return reply;
}
