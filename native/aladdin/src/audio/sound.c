/*
 * sound.c: the game's side of the sound (sound.h), on the game thread.
 *
 * The original waited, before each request, for the driver to echo the last one's sequence number, and moved songs and
 * sample sets over by the IPL's handshake, holding the requests meanwhile. Here a request reaches the driver's queue at
 * once, a song is its number, and the bank (loaded with game.dat) is handed over whole, so the waits and the hold have no
 * counterpart; the order of everything sent is kept.
 */
#include <string.h>

#include "nshvc/nshvc.h"
#include "audio/music.h"
#include "audio/sound.h"
#include "data/sound_tables.h"
#include "system/runahead.h"
#include "system/state.h"

#define LEVEL_QUIET_FIRST 0x0014
#define LEVEL_QUIET_END 0x001F

static uint8_t sets_loaded;
static nshvc_sample samples[SOUND_SAMPLES];    /* the driver's from MUSIC_START on; not written again */

static void request_add(uint8_t command, uint8_t speed)
{
    SoundRequest *r;

    if (!command || (g.level >= LEVEL_QUIET_FIRST && g.level < LEVEL_QUIET_END))
        return;
    r = &g.sound_requests[g.sound_request_write % SOUND_REQUESTS];
    r->command = command;
    r->speed = speed;
    g.sound_request_write = (uint8_t)((g.sound_request_write + 1) % SOUND_REQUESTS);
}

void SoundQueueAdd(uint8_t command) { request_add(command, 0); }

void SoundQueueF0(void) { SoundQueueAdd(SOUND_STOP_ALL); }
void SoundQueueF1(void) { SoundQueueAdd(SOUND_EFFECTS_STOP); }
void SoundQueueF2(void) { SoundQueueAdd(SOUND_MUSIC_STOP); }

void SoundQueueF5WithA(uint8_t speed) { request_add(SOUND_FADE_OUT, speed); }
void SoundQueueF5With4(void) { SoundQueueF5WithA(4); }
void SoundQueueF6(uint8_t speed) { request_add(SOUND_FADE_IN, speed); }
void SoundQueueF6With1(void) { SoundQueueF6(1); }

static void request_send(uint8_t command, uint8_t speed)
{
    MusicRequest m;

    if (runahead_ahead())       /* sound and music come from the real update only */
        return;
    m.kind = MUSIC_REQUEST;
    m.command = command;
    m.speed = speed;
    nshvc_music_send(&m, sizeof m);
}

void SoundCommandSend(void)
{
    const SoundRequest *r;

    if (g.sound_request_read == g.sound_request_write)
        return;
    r = &g.sound_requests[g.sound_request_read % SOUND_REQUESTS];
    request_send(r->command, r->speed);
    g.sound_request_read = (uint8_t)((g.sound_request_read + 1) % SOUND_REQUESTS);
}

/* The original's lists 0, 3 and 6: the driver started, then each set's load, which stopped everything first. Here each
   entry of the bank's sample directory is loaded as an engine sample (entries that share a start and loop share the
   sample). */
void SoundSetsLoad(void)
{
    const SoundBank *b;

    if (sets_loaded || runahead_guard())
        return;
    sets_loaded = 1;
    b = sound_bank();
    for (int i = 0; i < SOUND_SAMPLES; i++) {
        const SoundSample *e = &b->sample[i];

        samples[i] = e->same_as != i ? samples[e->same_as] : nshvc_sample_load(e->data, e->bytes, e->format == SOUND_SAMPLE_PCM16 ? NSHVC_SAMPLE_PCM16 : NSHVC_SAMPLE_BRR, e->loop);
    }
    music_start(b, samples);
    request_send(SOUND_STOP_ALL, 0);
    request_send(SOUND_STOP_ALL, 0);
}

void sound_resume_slot(void)
{
    SoundSetsLoad();
    SoundQueueAdd(SOUND_MUSIC_GO_ON);
}

const nshvc_sample *sound_samples(void)
{
    return sets_loaded ? samples : NULL;
}

/* Song `song` (16-54) played: everything stopped, then the song from its start (the original's load of its list and
   command $FA). The game asks only for songs; another number would stop everything and start the song loaded again, as
   the original's empty list did. */
void SongPlay(uint8_t song)
{
    MusicSong m;

    if (runahead_ahead())
        return;
    m.kind = MUSIC_SONG;
    m.song = song >= SOUND_SONG_FIRST && song < SOUND_SONG_FIRST + SOUND_SONGS ? (uint8_t)(song - SOUND_SONG_FIRST) : DRIVER_NO_SONG;
    nshvc_music_send(&m, sizeof m);
}
