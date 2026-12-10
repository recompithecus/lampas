/* Slot format 1 records level sequence, play duration and updates since process start,
   not save order. The engine's host knows the actual save directory even without an override. */
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "audio/sound.h"
#include "host.h"
#include "nshvc/nshvc.h"
#include "system/launch_continue.h"
#include "system/saves.h"
#include "system/settings.h"

typedef struct { int slot; int64_t major; uint32_t minor; } SlotTime;

static int modified(int slot, SlotTime *out)
{
    char name[32], path[1400];
    saves_name(slot, name, sizeof name);
    int n = snprintf(path, sizeof path, "%s/%s", host_save_dir(), name);
    if (n < 0 || (size_t)n >= sizeof path)
        return 0;
    out->slot = slot;
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA attr;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &attr) || (attr.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return 0;
    /* Only ordering matters: compare both halves of the 100-ns FILETIME as unsigned integers. */
    out->major = attr.ftLastWriteTime.dwHighDateTime;
    out->minor = attr.ftLastWriteTime.dwLowDateTime;
#else
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
        return 0;
    out->major = st.st_mtime;
#if defined(__APPLE__)
    out->minor = st.st_mtimespec.tv_nsec;
#else
    out->minor = st.st_mtim.tv_nsec;
#endif
#endif
    return 1;
}

static int newest_first(const void *left, const void *right)
{
    const SlotTime *a = left, *b = right;
    if (a->major != b->major) return a->major > b->major ? -1 : 1;
    if (a->minor != b->minor) return a->minor > b->minor ? -1 : 1;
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
