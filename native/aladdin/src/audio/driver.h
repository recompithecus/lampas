/*
 * driver.h: Aladdin's sound driver as the game's music code: its state, all on the audio thread.
 *
 * The driver plays 16 channels on the 8 voices: 8 for the music, 8 for sound effects, effect channel n over voice n. A
 * voice an effect holds is not touched by its music channel, which goes on counting its notes so that it can come back
 * when the effect ends. It plays the songs and effects of the sound bank (data/sound_tables.h) and gives each voice its
 * sample, envelope, pitch and volume through the engine.
 *
 * Its state is plain data (no pointers): the snapshot copies it whole and the developer's state hash reads it.
 */
#ifndef ALADDIN_DRIVER_H
#define ALADDIN_DRIVER_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "data/sound_tables.h"

#define DRIVER_VOICES 8
#define DRIVER_CHANNELS 16          /* 0-7 the music's, 8-15 the effects' */
#define DRIVER_TICK_SAMPLES 256     /* the driver ticks every 256 output samples (125.16 a second, 8 ms) */
#define DRIVER_NO_SONG 0xFF

typedef enum { FADE_NONE, FADE_OUT, FADE_IN } FadeWay;

typedef struct Channel {
    uint16_t next;              /* its next event (SOUND_NO_TRACK: it plays none) */
    uint8_t octave;             /* 0-7 */
    uint8_t up_two;             /* two octaves up */
    uint8_t triplets;           /* the notes take the triplet lengths */
    uint8_t dotted;             /* the next note dotted */
    uint8_t tie_next;           /* the next note tied to this one */
    uint8_t tied;               /* this note tied to the last: no key-on, no release */
    uint8_t time;               /* the note's time left, in tempo steps */
    uint16_t gate;              /* the note's time until its release, in tempo units */
    uint8_t gate_fraction;      /* the part of a note's time it sounds, /256 */
    uint8_t loops[4];           /* the loop counters */
    uint8_t slide_on, slide_up; /* the pitch slides to the note, up or down */
    uint8_t vibrato_restart;    /* the vibrato starts again at each key-on */
    uint8_t vibrato_quarter;    /* 0-3: the vibrato's quarter turn */
    uint8_t vibrato_depth, tremolo_depth, lfo_rate, lfo_phase;
    uint8_t slide_rate;
    uint16_t pitch;             /* semitone in the high byte, its fraction in the low */
    uint16_t target;            /* the last note's pitch, a slide's end */
    uint8_t transpose, fine_tune;
    uint16_t pitch_scale;       /* the instrument's tuning, 8.8 */
    uint8_t volume;
    uint8_t adsr_on, attack, decay; /* the instrument's, given again at each key-on (its sustain stays as it gave it) */
    SoundGain key_on_gain;      /* the gain a key-on gives */
    uint8_t pan;                /* $80 the middle */
    uint8_t instrument;         /* a music channel's instrument plus 1 (0 none): given back when an effect leaves its voice */
    uint8_t priority;           /* an effect channel's effect's (0: none plays) */
    uint16_t tempo;             /* an effect's own tempo */
    uint8_t tempo_count;        /* its tempo's fraction carried */
} Channel;

typedef struct Voice {
    /* what the engine was given last (the envelope's parts are given together, so a change of one gives them all) */
    uint8_t sample;             /* a directory entry */
    uint8_t adsr_on;            /* the ADSR shapes the envelope; else the gain */
    uint8_t attack, decay, sustain_level, sustain_rate;
    SoundGain gain;
    uint16_t pitch;
    int8_t left, right;
    uint8_t echo;
    /* who has it and what is due */
    uint8_t effect_holds;       /* its effect channel plays */
    uint8_t music_key_on, effect_key_on;    /* a key-on due at the next voices' update: for the music, for an effect */
    uint8_t restore;            /* its music channel's instrument due again at the next update (an effect left it) */
    uint8_t key_off;            /* a key-off due at the end of this step */
    uint8_t music_echo, effect_echo;        /* the echo its music channel asks for, its effect channel */
} Voice;

/* the echo as the engine was given it */
typedef struct EchoGiven {
    uint8_t delay;
    int8_t feedback, left, right;
    int8_t fir[8];
    uint8_t writes;             /* the echo's sum written back to its buffer */
} EchoGiven;

typedef struct Driver {
    uint8_t ready;
    uint8_t voices_due;         /* the next tick brings the voices up to date; else it steps the channels */
    uint8_t music_paused, mono;
    uint8_t song;               /* the song loaded: its index in the bank (DRIVER_NO_SONG before the first) */
    uint16_t samples;           /* output samples since the last tick */
    Channel ch[DRIVER_CHANNELS];
    Voice voice[DRIVER_VOICES];
    uint16_t tempo;             /* the song's: tempo units a tick, 8.8 tempo steps */
    uint8_t tempo_count;        /* its fraction carried */
    uint8_t volume;             /* the song's, on the level curve */
    uint8_t transpose;          /* the song's */
    uint8_t fade;               /* FadeWay */
    uint16_t fade_speed, fade_level;
    uint8_t echo_set;           /* the echo set in use */
    int16_t echo_count;         /* the voices' updates since the echo's delay last changed, from minus the old delay's
                                   length: below 0 the echo is off, then up to echo_clear_end every voice is echoed at volume 0 */
    int16_t echo_clear_end;
    EchoGiven echo;
} Driver;

extern Driver d;

/* the music code (driver.c), audio thread */
void driver_start(const SoundBank *bank, const nshvc_sample *samples);  /* the samples: the engine's, by directory entry */
void driver_tick(void);
void driver_music_enabled(int on);   /* audio thread; no change to sequencer or snapshot */
void driver_request(uint8_t command, uint8_t speed);    /* a request of the game's queue (sound.h) */
void driver_song(uint8_t song);     /* everything stopped, then song `song` (an index in the bank) from its start;
                                       DRIVER_NO_SONG: the song loaded */
void driver_reapply(void);          /* after a snapshot put the state in: the engine given it all again, every voice keyed off */

#endif
