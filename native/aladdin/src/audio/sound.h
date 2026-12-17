/*
 * sound.h: the game's sound, as the rest of the game calls it (game thread).
 *
 * The game's requests queue in a ring in g (16 of them; the most the game ever has waiting is 5), and one goes to the
 * driver an update (SoundCommandSend, the NMI's send): the original's driver took one an update, so requests made
 * together reach it an update apart, and the sound keeps that. A request is:
 *   $00-$EF  an effect: the effect bank's entry n (taken off its 81 entries until below)
 *   $F0      stop everything          $F1  stop the effects
 *   $F2      stop the music           $F3  pause the music
 *   $F4      the music goes on        $F5  fade the music out (at its speed)
 *   $F6      fade the music in (at its speed)
 *   $F7      stereo                   $F8  mono
 *   $FB      the loaded song again from its start
 * The songs themselves ($10-$36) play with SongPlay, which reaches the driver at once.
 */
#ifndef ALADDIN_SOUND_H
#define ALADDIN_SOUND_H

#include <stdint.h>

#include "nshvc/nshvc.h"

enum {
    SOUND_STOP_ALL = 0xF0,
    SOUND_EFFECTS_STOP = 0xF1,
    SOUND_MUSIC_STOP = 0xF2,
    SOUND_MUSIC_PAUSE = 0xF3,
    SOUND_MUSIC_GO_ON = 0xF4,
    SOUND_FADE_OUT = 0xF5,
    SOUND_FADE_IN = 0xF6,
    SOUND_STEREO = 0xF7,
    SOUND_MONO = 0xF8,
    SOUND_SONG_AGAIN = 0xFB
};

/* The levels $14-$1E (g.level) queue no sound: SoundQueueAdd's rule. */

/* @routine 81:FA00 SoundQueueAdd: request `command` (0 queues nothing) */
void SoundQueueAdd(uint8_t command);
/* @routine 81:F9F0 SoundQueueF0, 81:F9FE SoundQueueF1, 81:F9F7 SoundQueueF2 */
void SoundQueueF0(void);
void SoundQueueF1(void);
void SoundQueueF2(void);
/* @routine 81:F9E3 SoundQueueF5WithA: fade out at `speed` (the level's whole steps a tick, /256; 0 would clear the fade:
   the game never asks for it, and the original's queue would have taken the request after as the speed);
   81:F9E1 SoundQueueF5With4 at speed 4 */
void SoundQueueF5WithA(uint8_t speed);
void SoundQueueF5With4(void);
/* @routine 81:F9D4 SoundQueueF6: fade in at `speed`; 81:F9D2
   SoundQueueF6With1 at speed 1 */
void SoundQueueF6(uint8_t speed);
void SoundQueueF6With1(void);

/* @routine 80:B463 SoundCommandSend: the next queued request to the driver;
   once an update, where the original's NMI sent it */
void SoundCommandSend(void);

/* @routine 80:B4AA SoundSetsLoad: the driver and both sample sets, the first
   time it is called; the game's power-on calls it */
void SoundSetsLoad(void);

/* After a player loads a slot: prepare the driver if boot was skipped, then unpause saved music. */
void sound_resume_slot(void);

/* @routine 81:FA23 SongPlay: song `song` loaded and started from its start */
void SongPlay(uint8_t song);

/* the engine's samples SoundSetsLoad made, by the sample directory's entry (NULL before) */
const nshvc_sample *sound_samples(void);

/* The engine's music code (music.h): game.music.hz = MUSIC_HZ,
   game.music.tick = music_tick, game.music.queue_bytes = MUSIC_QUEUE_BYTES. */

#endif
