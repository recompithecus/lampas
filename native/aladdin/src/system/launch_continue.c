/* Slot format 1 records level sequence, play duration and updates since process start,
   not save order. The engine's host knows the actual save directory even without an override. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>

#include "audio/sound.h"
#include "host.h"
#include "nshvc/nshvc.h"
#include "system/launch_continue.h"
#include "system/saves.h"
#include "system/settings.h"

typedef struct { int slot; time_t sec; long ns; } SlotTime;

static int modified(int slot, SlotTime *out)
{
    char name[32], path[1400];
    struct stat st;
    saves_name(slot, name, sizeof name);
    int n = snprintf(path, sizeof path, "%s/%s", host_save_dir(), name);
    if (n < 0 || (size_t)n >= sizeof path || stat(path, &st) != 0 || !S_ISREG(st.st_mode))
        return 0;
    out->slot = slot;
    out->sec = st.st_mtime;
#if defined(__APPLE__)
    out->ns = st.st_mtimespec.tv_nsec;
#elif defined(_WIN32)
    out->ns = 0;
#else
    out->ns = st.st_mtim.tv_nsec;
#endif
    return 1;
}

static int newest_first(const void *left, const void *right)
{
    const SlotTime *a = left, *b = right;
    if (a->sec != b->sec) return a->sec > b->sec ? -1 : 1;
    if (a->ns != b->ns) return a->ns > b->ns ? -1 : 1;
    return a->slot - b->slot;
}

int launch_continue(void)
{
    SlotTime slots[SAVE_SLOTS];
    int count = 0;
    if (!settings_continue())
        return 0;
    for (int i = 0; i < SAVE_SLOTS; i++)
        if (modified(i, &slots[count]))
            count++;
    qsort(slots, (size_t)count, sizeof *slots, newest_first);
    for (int i = 0; i < count; i++) {
        if (saves_load(slots[i].slot)) {
            SoundSetsLoad();  /* skipped with the logo; precedes the snapshot restore at the next update */
            fprintf(stderr, "continue: loaded slot %d\n", slots[i].slot + 1);
            return 1;
        }
    }
    fprintf(stderr, "continue: no usable save; starting normally\n");
    return 0;
}
