#ifndef TEST_EXTENDED

#include <assert.h>
#include "console.h"
static Line line;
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
    check("SYS.STATUS\n", "OK CLK=170000000 MOTION=OFF\r\n");
    check("MOVE\n", "ERR COMMAND\r\n");
    check("01234567890123456789012345678901PING\n", "ERR FRAME\r\n");
    consume(&line, 0x100);
    check("PING\n", "ERR FRAME\r\n");
    check("PING\n", "PONG\r\n");
}

#endif // TEST_EXTENDED
