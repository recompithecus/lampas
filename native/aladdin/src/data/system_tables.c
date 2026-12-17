#include "data/pool.h"
#include "data/store.h"

#include "data/system_tables.h"

#define LEVELS 256              /* every level byte */

#define RESTARTS 16             /* the restart points decoded (the game uses 0 and 1); past them the bytes are read as the original's */


static int8_t gfx_sets[LEVELS][2];                  /* set a, set b */

static LevelStart starts[LEVELS][RESTARTS];

int8_t level_gfx_set_a(uint8_t level) { return gfx_sets[level][0]; }

int8_t level_gfx_set_b(uint8_t level) { return gfx_sets[level][1]; }

LevelStart level_start(uint8_t level, uint8_t restart)
{
    return starts[level][restart % RESTARTS];
}

/* this file's section of game.dat (store.h) */
void system_tables_store(Store *s)
{
    STORE(s, gfx_sets);
    STORE(s, starts);
}
