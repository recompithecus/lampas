/*
 * sound_tables.h: the sound's own tables (the sound session's file): the songs, the effects, the instruments, the samples
 * and the driver's tables, as the converter (tools/convert/sound_tables.c) made them from the cartridge's upload lists
 * and game.dat holds them, what audio/'s driver plays.
 *
 * A track is a list of events: notes and the commands between them, each command with its values; its jumps and loops
 * name the event they go to. Every song's and effect's tracks are in one array, and a channel plays one by holding the
 * index of its next event. The tracks were checked, all of them (every event any track reaches, from each song's and
 * effect's starts): no track reads past its own song or the effect bank, no jump lands inside another event, and the
 * values the commands take are the ones the comments below give.
 */
#ifndef ALADDIN_SOUND_TABLES_H
#define ALADDIN_SOUND_TABLES_H

#include <stdint.h>

#define SOUND_TRACKS 8              /* a song's or an effect's tracks, one for each channel */
#define SOUND_SONG_FIRST 0x10       /* SongPlay's numbers: the songs are 16-54 */
#define SOUND_SONGS 39
#define SOUND_EFFECTS 81            /* the effect bank's entries (sound commands below $F0, taken off 81 until below) */
#define SOUND_INSTRUMENTS 78
#define SOUND_SAMPLES 78            /* the sample directory's entries */
#define SOUND_ECHO_SETS 2
#define SOUND_NO_TRACK 0            /* the event index of no track (the array's first event is none's) */

/* what a track's event does (the original's command byte in each comment) */
typedef enum {
    TRACK_NOTE,                 /* a note (byte $20 up): its length and semitone; semitone 0 a rest */
    TRACK_TRIPLETS_TOGGLE,      /* $00: the triplet lengths on or off */
    TRACK_TIE_TOGGLE,           /* $01: the next note tied to this one, or not */
    TRACK_DOTTED,               /* $02: the next note dotted */
    TRACK_UP_TWO_TOGGLE,        /* $03: two octaves up, or not */
    TRACK_FLAGS,                /* $04: two octaves up, the triplets and the tie, set */
    TRACK_TEMPO,                /* $05: the tempo: the song's, or an effect's own */
    TRACK_GATE,                 /* $06: the part of a note's time it sounds, /256 */
    TRACK_VOLUME,               /* $07: the channel's volume, a level on the curve */
    TRACK_INSTRUMENT,           /* $08 */
    TRACK_OCTAVE,               /* $09 */
    TRACK_SONG_TRANSPOSE,       /* $0A: the song's transpose (a music channel's only) */
    TRACK_TRANSPOSE,            /* $0B: the channel's */
    TRACK_FINE_TUNE,            /* $0C: added to each note's pitch, signed, in 1/256 semitones */
    TRACK_SLIDE_RATE,           /* $0D: each note slides from the last at this rate; 0 none */
    TRACK_LOOP,                 /* $0E-$11: back to `to` while its counter runs */
    TRACK_LOOP_LAST,            /* $12-$15: to `to` on the counter's last pass only, setting the flags */
    TRACK_JUMP,                 /* $16 */
    TRACK_END,                  /* $17 */
    TRACK_PAN,                  /* $18: $80 the middle */
    TRACK_SONG_VOLUME,          /* $19: the song's volume, a level on the curve (a music channel's only) */
    TRACK_LFO,                  /* $1A: one of the vibrato's settings */
    TRACK_ECHO_SET,             /* $1B: the echo set, when it is not the one in use */
    TRACK_ECHO,                 /* $1C: the voice's echo on or off */
    TRACK_RELEASE,              /* $1D: the gain a key-on gives: an exponential fall at this rate */
    TRACK_NOTHING               /* $1E, $1F: a value taken and nothing done (no track has one) */
} TrackOp;

/* the settings of TRACK_LFO (no track uses another) */
enum { LFO_VIBRATO_DEPTH, LFO_TREMOLO_DEPTH, LFO_RATE };

/* the flags TRACK_FLAGS and TRACK_LOOP_LAST set (each a 0 or 1; their values have no other bits) */
typedef struct TrackFlags {
    uint8_t up_two, triplets, tie_next;
} TrackFlags;

/* a gain, as the engine takes it */
typedef struct SoundGain {
    uint8_t mode;               /* nshvc_gain_mode */
    uint8_t value;
} SoundGain;

typedef struct TrackEvent {
    uint8_t op;                 /* TrackOp */
    union {
        struct { uint8_t length, semitone; } note;  /* length 1-7 (the byte's top 3 bits), semitone 0-31 */
        uint8_t value;          /* the commands with one value */
        uint8_t octave;         /* 0-7 */
        uint8_t instrument;     /* < SOUND_INSTRUMENTS */
        uint8_t pan;            /* $80 the middle */
        uint8_t echo_on;
        uint8_t echo_set;       /* < SOUND_ECHO_SETS */
        uint16_t tempo;         /* tempo units a tick, 8.8 tempo steps */
        uint16_t to;            /* a jump's event */
        SoundGain release;
        TrackFlags flags;
        struct { uint8_t setting, value; } lfo;
        struct {
            uint8_t counter;    /* 0-3: a channel's four loop counters */
            uint8_t count;      /* TRACK_LOOP: the passes */
            TrackFlags flags;   /* TRACK_LOOP_LAST: the flags it sets */
            uint16_t to;
        } loop;
    } u;
} TrackEvent;

typedef struct Instrument {
    uint8_t sample;             /* its sample: a directory entry, < SOUND_SAMPLES */
    uint8_t adsr_on;            /* the ADSR shapes its envelope; else the gain */
    uint8_t attack, decay, sustain_level, sustain_rate;
    SoundGain gain;
    uint16_t pitch_scale;       /* its tuning, 8.8 */
} Instrument;

typedef struct EchoSet {
    int8_t main_left, main_right;   /* the whole mix's volume */
    int8_t left, right;         /* the echo's volume, given once the echo has settled */
    uint8_t delay;              /* in 16 ms steps */
    int8_t feedback;
    int8_t fir[8];
} EchoSet;

typedef struct SoundEffect {
    uint8_t priority;           /* 1 up: an effect takes the channels whose own effect's priority is not above its own; 0 an
                                   empty entry */
    uint16_t track[SOUND_TRACKS];   /* by channel; SOUND_NO_TRACK where its track is only the end */
} SoundEffect;

/* a sample's data as the engine takes it (nshvc_sample_load): 16-bit PCM, the BRR blocks decoded by the engine's own rules
   (the converter checks that this plays exactly as the BRR would), or the BRR blocks themselves for a sample whose loop the
   PCM could not reproduce */
enum { SOUND_SAMPLE_BRR, SOUND_SAMPLE_PCM16 };

typedef struct SoundSample {
    const uint8_t *data;        /* its data; none (bytes 0) where same_as is another entry */
    uint32_t bytes;
    uint32_t loop;              /* its loop point, a byte offset in `data` */
    uint8_t format;             /* SOUND_SAMPLE_* */
    uint8_t same_as;            /* the first entry with the same start and loop (itself when none before has) */
} SoundSample;

typedef struct SoundBank {
    uint8_t lengths[3][7];      /* a note's time in tempo steps, by its length less 1: plain, triplet, dotted */
    uint8_t octave_semitones[16];   /* by octave, plus 8 two octaves up */
    uint8_t level_curve[33];    /* the level curve's 17 points, and the pan curve's first 16 after (a level past the top reads
                                   them, as the original's did) */
    uint8_t pan_curve[22];
    uint16_t pitches[13];       /* an octave's pitches, its top one again last */
    uint8_t music_volume;       /* the effect bank's level for the music's volumes, on the curve */
    EchoSet echo[SOUND_ECHO_SETS];
    Instrument instrument[SOUND_INSTRUMENTS];
    SoundSample sample[SOUND_SAMPLES];
    SoundEffect effect[SOUND_EFFECTS];
    uint16_t song[SOUND_SONGS][SOUND_TRACKS];   /* each song's tracks by channel; SOUND_NO_TRACK where it has none */
    const TrackEvent *events;   /* every track's events */
    uint32_t event_count;
} SoundBank;

/* the bank, loaded with game.dat */
const SoundBank *sound_bank(void);


#endif
