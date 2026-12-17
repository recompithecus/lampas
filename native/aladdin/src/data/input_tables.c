
/*
 * input_tables.c: the demos' pad scripts at $84:F700, two bytes an entry:
 * pad 1's high byte, then its frame count.
 */
#include "data/data.h"

#include "data/input_tables.h"
#include "data/pool.h"
#include "data/store.h"

#define DEMO_SCRIPT_BYTES 0x900     /* $84:F700 to the bank's end: every offset a demo's page can step to */

/* the scripts' entries, by the byte offset g.demo_input_at keeps (each offset decoded, even or odd, as a step may
   start at either) */
static DemoStep demo_steps[DEMO_SCRIPT_BYTES];

/* the script holds the buttons' high half: directions, Start, Select, Y, B */
DemoStep demo_step_at(uint16_t at)
{
    return demo_steps[at % DEMO_SCRIPT_BYTES];
}

uint16_t demo_step_next(uint16_t at)
{
    return (uint16_t)((at & 0xFF00u) | ((at + 2u) & 0xFFu));
}

/* this file's section of game.dat (store.h) */
void input_tables_store(Store *s)
{
    STORE(s, demo_steps);
}
