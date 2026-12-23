#include <assert.h>
#include "console.h"
static Line line;
static void snapshot(Report kind, uint32_t values[3])
{
    values[0] = kind == REPORT_STATUS ? 170000000U : UINT32_MAX;
    values[1] = 1234;
    values[2] = 0;
}
static void check(const char *input, const char *expected)
{
    const char *reply = NULL;
    while (*input) {
        const char *r = consume(&line, (unsigned char)*input++);
        if (r) { assert(!reply); reply = r; }
    }
    assert(expected ? reply && !strcmp(reply, expected) : !reply);
}
int main(void)
{
    check("PI", NULL);
    check("NG\r\n", "PONG\r\n");
    check("SYS.STATUS\n", "OK CLK=170000000 MOTION=OFF UP_MS=1234 RX_PENDING_ERROR=0\r\n");
    check("SYS.MEM\n", "OK TOTAL=4294967295 FREE=1234 MIN_FREE=0\r\n");
    check("SYS.TASKS\r", "OK MIN_CONSOLE=4294967295 MIN_LED=1234 MIN_IDLE=0\r\n");
    check("MOVE\n", "ERR COMMAND\r\n");
    check("01234567890123456789012345678901PING\n", "ERR FRAME\r\n");
    consume(&line, 0x100);
    check("PING\n", "ERR FRAME\r\n");
    check("PING\n", "PONG\r\n");
}
