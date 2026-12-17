/*
 * music.h: the messages from the game thread to the music code, and the music code's entry (nshvc_music.tick, once an
 * output sample at 32,040 Hz).
 */
#ifndef ALADDIN_MUSIC_H
#define ALADDIN_MUSIC_H

#include <stdint.h>

#include "audio/driver.h"

#define MUSIC_HZ 32040
#define MUSIC_MESSAGE_MAX (sizeof(Driver) + 16)
#define MUSIC_QUEUE_BYTES 16384u    /* the requests, and a snapshot's sound state (MUSIC_RESTORE) */

enum {
    MUSIC_START = 1,    /* the driver starts on the bank and samples, kept by the game thread unchanged from then on */
    MUSIC_REQUEST,      /* a request of the game's queue */
    MUSIC_SONG,         /* a song played */
    MUSIC_OUTPUT,       /* kind, music enabled (0/1); applies to this process, never a slot */
    MUSIC_RESTORE       /* a snapshot's sound state: the Driver */
};

typedef struct {
    uint8_t kind;
    const SoundBank *bank;
    const nshvc_sample *samples;
} MusicStart;

typedef struct {
    uint8_t kind;
    uint8_t command;    /* the request: below $F0 an effect, else the driver's own (sound.h) */
    uint8_t speed;      /* a fade's */
} MusicRequest;

typedef struct {
    uint8_t kind;
    uint8_t song;       /* an index in the bank's songs, or DRIVER_NO_SONG (the song loaded again) */
} MusicSong;

void music_tick(void);
void music_start(const SoundBank *bank, const nshvc_sample *samples);
void music_set_enabled(int on);          /* game thread; can be set before driver startup */

/* the snapshot (system/snapshot.c): the driver's state, MUSIC_SNAPSHOT_BYTES of it; save: 1 on success; load: the state is
   put in at the audio code's next sample and every voice is given its settings again */
#define MUSIC_SNAPSHOT_BYTES sizeof(Driver)
uint64_t music_state_hash(uint64_t h);   /* headless: FNV-1a of the driver's state (the developer's state hash) */
int music_snapshot_save(uint8_t *out);
/* the state is kept and sent (as a message, in order with the requests) by music_snapshot_commit, which runs at the start
   of the next update: so the driver is put in between the messages of the updates before and those of the update after,
   and the song goes on from its place as if the update after the save came next. SoundSetsLoad must have queued the
   driver start first. */
void music_snapshot_load(const uint8_t *in);
void music_snapshot_commit(void);
void music_take(const uint8_t *message, uint32_t size);    /* one message, as music_tick takes it */

#endif
