#include <assert.h>
#include "step_bench.h"
#include "console.h"
static Line line;
static unsigned triggers;
static bool ready, direction;
static bool trigger_ready(void) { return ready; }
static void trigger_shot(void) { ++triggers; }
static void set_direction(bool positive) { direction = positive; }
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
    check("BENCH.STEP +1\n", "ERR TIMER\r\n");
    ready = true;
    check("BENCH.STEP +0\n", "ERR ARG\r\n");
    check("BENCH.STEP 10\n", "ERR ARG\r\n");
    check("BENCH.STEP -3201\n", "ERR ARG\r\n");
    check("BENCH.STEP +1x\n", "ERR ARG\r\n");
    assert(!triggers);
    const char *commands[] = {"BENCH.STEP +1\r\n", "BENCH.STEP -10\n", "BENCH.STEP +3200\n"};
    unsigned counts[] = {1, 10, 3200};
    for (unsigned i = 0; i < 3; ++i) {
        triggers = 0;
        check(commands[i], "OK STARTED\r\n");
        check("BENCH.STATUS\n", "OK BUSY\r\n");
        check("BENCH.STEP -1\n", "ERR BUSY\r\n");
        check("PING\n", "PONG\r\n");
        assert(direction == (i != 1));
        for (unsigned j = 0; j < counts[i]; ++j) {
            assert(triggers == j + 1 && shots_left == counts[i] - j);
            shot_complete();
        }
        shot_complete();
        assert(triggers == counts[i]);
        check("BENCH.STATUS\n", "OK IDLE\r\n");
    }
    check("01234567890123456789012345678901PING\n", "ERR FRAME\r\n");
    consume(&line, 0x100);
    check("PING\n", "ERR FRAME\r\n");
    check("PING\n", "PONG\r\n");
}
