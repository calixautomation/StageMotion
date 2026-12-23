#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
typedef enum { REPORT_MEMORY, REPORT_STACKS, REPORT_STATUS } Report;
static void snapshot(Report kind, uint32_t values[3]);

/* One console owns this buffer. Each value needs at most 10 digits. */
static inline const char *report(Report kind)
{
    static const char *const labels[][3] = {
        {"OK TOTAL=", " FREE=", " MIN_FREE="},
        {"OK MIN_CONSOLE=", " MIN_LED=", " MIN_IDLE="},
        {"OK CLK=", " MOTION=OFF UP_MS=", " RX_PENDING_ERROR="}
    };
    static char out[96];
    uint32_t values[3];
    snapshot(kind, values);
    char *p = out;
    for (unsigned i = 0; i < 3; ++i) {
        const char *label = labels[kind][i];
        while (*label) *p++ = *label++;
        uint32_t n = values[i];
        char digits[10];
        unsigned count = 0;
        do {
            digits[count++] = '0' + n % 10U;
            n /= 10U;
        } while (n);
        while (count) *p++ = digits[--count];
    }
    *p++ = '\r';
    *p++ = '\n';
    *p = 0;
    return out;
}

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
        reply = report(REPORT_STATUS);
    else if (!strcmp(line->data, "SYS.MEM"))
        reply = report(REPORT_MEMORY);
    else if (!strcmp(line->data, "SYS.TASKS"))
        reply = report(REPORT_STACKS);
    else if (!strcmp(line->data, "BENCH.STATUS"))
        reply = shots_left ? "OK BUSY\r\n" : "OK IDLE\r\n";
    else if (!strncmp(line->data, "BENCH.STEP ", 11)) {
        const char *arg = line->data + 11;
        bool valid = *arg == '+' || *arg == '-';
        const char *n = valid ? arg + 1 : "";
        uint32_t count = !strcmp(n, "1") ? 1U : !strcmp(n, "10") ? 10U :
                         !strcmp(n, "3200") ? 3200U : 0U;
        reply = valid && count ? bench_start(count, *arg == '+') : "ERR ARG\r\n";
    }
    else if (line->used)
        reply = "ERR COMMAND\r\n";
    line->used = 0;
    line->invalid = false;
    return reply;
}
