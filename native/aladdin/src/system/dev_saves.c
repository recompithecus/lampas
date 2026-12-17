/*
 * dev_saves.c: a developer's tool, off unless asked for by the environment: save and load a slot at a given update, to check
 * that a load puts the game back exactly (docs/aladdin/native/SAVES.md; native/checks/saves/exact.sh).
 *
 *   ALADDIN_DEV_SAVE_AT=U[,SLOT]   at the start of update U (before its step) the game is saved to SLOT (default 0)
 *   ALADDIN_DEV_LOAD_AT=V[,SLOT]   at the start of update V the slot is loaded and the update ends there (no step: the next
 *                                  update is the one after the save)
 *   ALADDIN_DEV_FAULT=1            planted fault for the check: the player's x is left as it was before the load (a field
 *                                  the snapshot "left out"), so the traces must then differ
 */
#include <stdio.h>
#include <stdlib.h>

#include "nshvc/nshvc.h"
#include "system/saves.h"
#include "system/state.h"
#include "system/system.h"

/* a setting U[,SLOT], read once (DevSaves runs every update): 1 when it is set */
typedef struct DevAt { int known, on, slot; uint64_t at; } DevAt;

static int parse(const char *name, DevAt *d, uint64_t *at, int *slot)
{
    if (!d->known) {
        const char *v = getenv(name);
        char *end;

        d->known = 1;
        if (v && *v) {
            d->on = 1;
            d->at = strtoull(v, &end, 0);
            d->slot = *end == ',' ? atoi(end + 1) : 0;
        }
    }
    *at = d->at;
    *slot = d->slot;
    return d->on;
}

/* in update, where the pause menu's update stands: 1 when a load ended the update */
int DevSaves(uint64_t u)
{
    static DevAt save_at, load_at;
    uint64_t at;
    int slot;

    if (parse("ALADDIN_DEV_SAVE_AT", &save_at, &at, &slot) && u == at) {
        static SaveCapture cap;

        saves_capture(&cap);
        SaveWrite result = saves_write(slot, &cap);
        fprintf(stderr, "dev_saves: update %llu saved to slot %d: %s\n", (unsigned long long)u, slot,
                result == SAVE_WRITE_OK ? "written" : result == SAVE_WRITE_FAILED ? "FAILED" : "written; order unconfirmed");
    }
    if (parse("ALADDIN_DEV_LOAD_AT", &load_at, &at, &slot) && u == at) {
        uint32_t keep = g.actors[0].x;
        int ok = saves_load(slot);

        fprintf(stderr, "dev_saves: update %llu loaded slot %d: %s\n", (unsigned long long)u, slot, ok ? "loaded" : "FAILED");
        if (ok && getenv("ALADDIN_DEV_FAULT"))
            g.actors[0].x = keep;
        return ok;
    }
    return 0;
}
