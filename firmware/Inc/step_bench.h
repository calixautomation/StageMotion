#pragma once
#include <stdint.h>
#include <stdbool.h>

/* Console is the only producer. Timer A IRQ consumes one shot at a time.
 * This bench implementation owns HRTIM1 and has no driver enable path. */
static volatile uint32_t shots_left;
static bool trigger_ready(void);
static void trigger_shot(void);
static void set_direction(bool positive);

static const char *bench_start(uint32_t count, bool positive)
{
    if (shots_left) return "ERR BUSY\r\n";
    if (!trigger_ready()) return "ERR TIMER\r\n";
    set_direction(positive);
    shots_left = count;
    trigger_shot();
    return "OK STARTED\r\n";
}

static void shot_complete(void)
{
    if (shots_left && --shots_left) trigger_shot();
}
