/* Slot format 1 records level sequence, play duration and updates since process start,
   not save order. The engine's host knows the actual save directory even without an override. */
#include <stdio.h>
#include <stdlib.h>
#include "audio/sound.h"
#include "system/save_file.h"
#include "nshvc/nshvc.h"
#include "system/launch_continue.h"
#include "system/saves.h"
#include "system/settings.h"

typedef struct { int slot; SaveFile file; } SlotTime;

static int modified(int slot, SlotTime *out)
{
    char name[32];
    saves_name(slot, name, sizeof name);
    out->slot = slot;
    return save_file_probe(name, &out->file) == FILE_PRESENT;
}

static int newest_first(const void *left, const void *right)
{
    const SlotTime *a = left, *b = right;
    if (a->file.time_hi != b->file.time_hi) return a->file.time_hi > b->file.time_hi ? -1 : 1;
    if (a->file.time_lo != b->file.time_lo) return a->file.time_lo > b->file.time_lo ? -1 : 1;
    return a->slot - b->slot;
}

static int resume(int slot)
{
    if (slot < 0 || !saves_load(slot)) return 0;
    sound_resume_slot();
    fprintf(stderr, "continue: loaded slot %d\n", slot + 1);
    return 1;
}

int launch_continue(void)
{
    SlotTime slots[SAVE_SLOTS];
    int count = 0;
    if (!settings_continue())
        return 0;
    int last = saves_last_written();
    if (resume(last)) return 1;
    for (int i = 0; i < SAVE_SLOTS; i++)
        if (i != last && modified(i, &slots[count]))
            count++;
    qsort(slots, (size_t)count, sizeof *slots, newest_first);
    for (int i = 0; i < count; i++)
        if (resume(slots[i].slot)) return 1;
    fprintf(stderr, "continue: no usable save; starting normally\n");
    return 0;
}
