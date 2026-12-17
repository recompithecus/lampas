/*
 * music.c: the music code on the audio thread. The engine runs it once an output sample; it takes the game's messages as
 * they come (the original's driver took its requests between ticks too), and ticks the driver every DRIVER_TICK_SAMPLES
 * samples. It never waits, locks, allocates or reads files.
 */
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "nshvc/nshvc.h"
#include "audio/music.h"
#include "system/runahead.h"

static _Alignas(16) uint8_t message[MUSIC_MESSAGE_MAX];

void music_take(const uint8_t *m, uint32_t size)
{
    switch (m[0]) {
    case MUSIC_START: {
        MusicStart s;

        if (size != sizeof s)
            return;
        memcpy(&s, m, sizeof s);
        driver_start(s.bank, s.samples);
        break;
    }
    case MUSIC_OUTPUT:
        if (size == 2)
            driver_music_enabled(m[1] != 0);
        break;
    case MUSIC_REQUEST: {
        MusicRequest r;

        if (size != sizeof r)
            return;
        memcpy(&r, m, sizeof r);
        driver_request(r.command, r.speed);
        break;
    }
    case MUSIC_SONG: {
        MusicSong s;

        if (size != sizeof s)
            return;
        memcpy(&s, m, sizeof s);
        driver_song(s.song);
        break;
    }
    case MUSIC_RESTORE:
        if (size != 1 + sizeof d || !d.ready)
            return;
        memcpy(&d, m + 1, sizeof d);
        if (d.ready)
            driver_reapply();
        break;
    }
}

/* ---- the snapshot: the driver's state to the game thread and back (music.h) ----
   The engine hands the game nothing from the audio thread, so the game asks by a flag the audio code answers at its next
   sample, after it has taken every message the game sent before. Headless there is one thread and the state is read where
   it lies. */

enum { SNAP_IDLE, SNAP_SAVE, SNAP_SAVED };

static atomic_int snap_state;
static Driver snap_stage;

static void snap_wait(void)
{
    for (int i = 0; i < 2000; i++) {        /* about two seconds */
        if (atomic_load(&snap_state) == SNAP_SAVED || atomic_load(&snap_state) == SNAP_IDLE)
            return;
#ifdef _WIN32
        Sleep(1);
#else
        usleep(1000);
#endif
    }
}

/* the developer's state hash (headless only, one thread): the driver's state, its tick's phase in it */
uint64_t music_state_hash(uint64_t h)
{
    const uint8_t *p = (const uint8_t *)&d;

    for (size_t i = 0; i < sizeof d; i++)
        h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

int music_snapshot_save(uint8_t *out)
{
    if (!d.ready)
        return 0;
    if (runahead_headless()) {
        memcpy(&snap_stage, &d, sizeof d);
    } else {
        atomic_store(&snap_state, SNAP_SAVE);
        snap_wait();
        if (atomic_load(&snap_state) != SNAP_SAVED) {
            atomic_store(&snap_state, SNAP_IDLE);
            return 0;
        }
    }
    memcpy(out, &snap_stage, MUSIC_SNAPSHOT_BYTES);
    atomic_store(&snap_state, SNAP_IDLE);
    return 1;
}

/* Both producer-side flags belong to the game thread. Restore follows MUSIC_START
   in the queue, even if the audio thread has not taken that message yet. */
static int start_sent;
static int music_enabled = 1;

void music_set_enabled(int on)
{
    music_enabled = on != 0;
    if (start_sent) {
        uint8_t m[] = { MUSIC_OUTPUT, (uint8_t)music_enabled };
        nshvc_music_send(m, sizeof m);
    }
}

void music_start(const SoundBank *bank, const nshvc_sample *samples)
{
    MusicStart s;

    memset(&s, 0, sizeof s);
    s.kind = MUSIC_START;
    s.bank = bank;
    s.samples = samples;
    nshvc_music_send(&s, sizeof s);
    start_sent = 1;
    if (!music_enabled)
        music_set_enabled(0);
}

static uint8_t pending[1 + MUSIC_SNAPSHOT_BYTES];
static int pending_on;

void music_snapshot_load(const uint8_t *in)
{
    pending[0] = MUSIC_RESTORE;
    memcpy(pending + 1, in, MUSIC_SNAPSHOT_BYTES);
    pending_on = 1;
}

void music_snapshot_commit(void)
{
    if (!pending_on)
        return;
    pending_on = 0;
    if (!start_sent) {
        fprintf(stderr, "snapshot: the sound driver is not running; the sound is left as it is\n");
        return;
    }
    nshvc_music_send(pending, sizeof pending);
}

void music_tick(void)
{
    uint32_t n;

    while ((n = nshvc_music_receive(message, sizeof message)) != 0)
        music_take(message, n);
    if (atomic_load(&snap_state) == SNAP_SAVE) {
        while ((n = nshvc_music_receive(message, sizeof message)) != 0)
            music_take(message, n);
        memcpy(&snap_stage, &d, sizeof d);
        atomic_store(&snap_state, SNAP_SAVED);
    }
    if (!d.ready)
        return;
    if (++d.samples == DRIVER_TICK_SAMPLES) {
        d.samples = 0;
        driver_tick();
    }
}
