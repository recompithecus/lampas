/* The engine queues a .new file then replaces the destination; save_read waits for it but cannot report its result. */
#ifndef SYSTEM_SAVE_FILE_H
#define SYSTEM_SAVE_FILE_H
#include <stdint.h>

typedef struct {
    uint64_t volume, id, size;
    int64_t time_hi;
    uint32_t time_lo;
} SaveFile;

enum { FILE_UNKNOWN = -1, FILE_MISSING, FILE_PRESENT };
int save_file_probe(const char *name, SaveFile *out);
int save_file_changed(const SaveFile *before, const SaveFile *after);
#endif
