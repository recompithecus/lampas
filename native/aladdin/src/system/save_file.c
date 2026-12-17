#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <sys/stat.h>
#endif

#include "host.h"
#include "system/save_file.h"

/* Use the same directory as nshvc_save_read, including on hosts that migrate a save folder. */
int save_file_probe(const char *name, SaveFile *out)
{
    char path[1400];
    int n = snprintf(path, sizeof path, "%s/%s", host_save_dir(), name);
    if (n < 0 || (size_t)n >= sizeof path) return FILE_UNKNOWN;
#ifdef _WIN32
    BY_HANDLE_FILE_INFORMATION f;
    HANDLE h = CreateFileA(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND ? FILE_MISSING : FILE_UNKNOWN;
    int ok = GetFileInformationByHandle(h, &f);
    CloseHandle(h);
    if (!ok || (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return FILE_UNKNOWN;
    out->volume = f.dwVolumeSerialNumber;
    out->id = (uint64_t)f.nFileIndexHigh << 32 | f.nFileIndexLow;
    out->size = (uint64_t)f.nFileSizeHigh << 32 | f.nFileSizeLow;
    out->time_hi = f.ftLastWriteTime.dwHighDateTime;
    out->time_lo = f.ftLastWriteTime.dwLowDateTime;
#else
    struct stat st;
    if (stat(path, &st)) return errno == ENOENT ? FILE_MISSING : FILE_UNKNOWN;
    if (!S_ISREG(st.st_mode)) return FILE_UNKNOWN;
    out->volume = st.st_dev;
    out->id = st.st_ino;
    out->size = st.st_size;
    out->time_hi = st.st_mtime;
#ifdef __APPLE__
    out->time_lo = st.st_mtimespec.tv_nsec;
#else
    out->time_lo = st.st_mtim.tv_nsec;
#endif
#endif
    return FILE_PRESENT;
}

int save_file_changed(const SaveFile *before, const SaveFile *after)
{
    return before->volume != after->volume || before->id != after->id || before->size != after->size ||
           before->time_hi != after->time_hi || before->time_lo != after->time_lo;
}
