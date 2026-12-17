/*
 * sound_tables.c: makes data/sound_tables.c's bank (sound_tables.h) from the cartridge (convert.h).
 *
 * The cartridge's upload lists (the table at $85:8000, 3 bytes a list: the list's address, bit 15 dropped, and its bank,
 * bit 7 set; a list is blocks of a length word, a sound-memory address word and the bytes, a length of 0 ending it) put
 * the sound's data in the sound memory: list 0 the driver's tables (its code comes back as zeros) and its echo sets, list
 * 1 the effect bank, list 2 the sample directory, the instruments and the BRR samples, lists 16-54 the songs, each one
 * block at $0D20 where the song loaded last is. The data names its parts by their places there (the bank its effects, a
 * song its tracks, a track its jumps), so a place is found in the block that holds it. Nothing here reads past its own
 * blocks: a song's tracks lie in its own block and an effect's in the bank's (the end command's value, which the driver
 * takes and drops, is the one byte a track's last end has past its song's block, and it is not read here).
 *
 * Each sample's BRR blocks are decoded here to 16-bit PCM by the engine's own rules (its decode in nshvc's sound.c: the
 * filters, the clamping and the 15-bit wrap), so the engine mixes exactly what it would from the BRR.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "data/sound_tables.c"
#include "convert.h"

#define LISTS_BANK 0x85
#define LISTS_ADDR 0x8000
#define LIST_ENTRIES 55
#define LIST_DRIVER 0
#define LIST_EFFECTS 1
#define LIST_SAMPLES 2
#define LIST_SONG_FIRST 16
#define PLACE_BLOCKS 8
#define EVENTS_MAX 40000
#define BRR_BLOCK 9

/* where the tables are in the sound memory */
enum {
    AT_LENGTHS_TRIPLET = 0x07DE,
    AT_LENGTHS = 0x07E5,
    AT_LENGTHS_DOTTED = 0x07EC,
    AT_OCTAVES = 0x07F3,
    AT_FIR_SETS = 0x0A83,       /* 8 coefficients a set */
    AT_LEVEL_CURVE = 0x0BAF,
    AT_PAN_CURVE = 0x0BC0,
    AT_PITCHES = 0x0CC2,        /* words */
    AT_ECHO_SETS = 0x0D10,      /* 8 bytes a set: the main volume, the echo's, its buffer's page (no use here), the delay,
                                   the feedback, the filter's set */
    AT_SONG = 0x0D20,           /* a song's 8 track places (high byte first), then its tracks */
    AT_EFFECT_COUNT = 0x1DB0,
    AT_MUSIC_VOLUME = 0x1DB1,
    AT_EFFECTS = 0x1DB2,        /* each entry's place, high byte first: its priority, then its 8 track places */
    AT_DIRECTORY = 0x3300,      /* each sample's start and loop, words */
    AT_INSTRUMENTS = 0x3438     /* 6 bytes: sample, ADSR (two bytes), gain, tuning (low byte first) */
};

/* the original's track command bytes */
enum {
    CMD_TRIPLETS = 0x00, CMD_TIE, CMD_DOTTED, CMD_UP_TWO, CMD_FLAGS, CMD_TEMPO, CMD_GATE, CMD_VOLUME, CMD_INSTRUMENT,
    CMD_OCTAVE, CMD_SONG_TRANSPOSE, CMD_TRANSPOSE, CMD_FINE_TUNE, CMD_SLIDE_RATE, CMD_LOOP = 0x0E, CMD_LOOP_LAST = 0x12,
    CMD_JUMP = 0x16, CMD_END, CMD_PAN, CMD_SONG_VOLUME, CMD_LFO, CMD_ECHO_SET, CMD_ECHO, CMD_RELEASE, CMD_NOTE = 0x20
};

/* the flags' bits in the commands that set them: two octaves up, the triplets, the tie */
#define FLAG_UP_TWO 0x08
#define FLAG_TRIPLETS 0x20
#define FLAG_TIE 0x40

/* a part of the sound memory: the list blocks that hold it */
typedef struct PlaceBlock {
    uint16_t to, length;        /* where the block goes in the sound memory, and its bytes */
    uint32_t at;                /* where its bytes are in the image */
} PlaceBlock;

typedef struct Place {
    PlaceBlock block[PLACE_BLOCKS];
    int blocks;
    int bad;                    /* a place outside its blocks was asked for */
} Place;

static TrackEvent events[EVENTS_MAX];

static void fail(const char *what, ...) __attribute__((format(printf, 1, 2)));
static void fail(const char *what, ...)
{
    char why[160], text[200];
    va_list a;

    va_start(a, what);
    vsnprintf(why, sizeof why, what, a);
    va_end(a);
    snprintf(text, sizeof text, "the sound: %s", why);
    convert_die(text);
}

/* list `list`'s blocks added to the place (none for an entry the cartridge leaves empty) */
static void place_add(Place *p, unsigned list)
{
    uint32_t e = cart_offset(LISTS_BANK, LISTS_ADDR) + 3 * list, at, walked = 0;
    uint16_t addr = cart16(e), len;

    if (list >= LIST_ENTRIES || (addr == 0 && cart8(e + 2) == 0))
        return;
    at = cart_offset((uint8_t)(cart8(e + 2) | 0x80), (uint16_t)(addr | 0x8000));
    while ((len = cart16(at)) != 0) {
        if (p->blocks < PLACE_BLOCKS) {
            p->block[p->blocks].length = len;
            p->block[p->blocks].to = cart16(at + 2);
            p->block[p->blocks++].at = at + 4;
        }
        at += 4u + len;
        walked += 4u + len;
        if (walked > CART_SIZE)
            fail("list %u has no end", list);
    }
}

static uint8_t byte_of(Place *p, uint16_t at)
{
    for (int i = 0; i < p->blocks; i++)
        if (at >= p->block[i].to && at - p->block[i].to < p->block[i].length)
            return cart8(p->block[i].at + (uint32_t)(at - p->block[i].to));
    p->bad = 1;
    return 0;
}

static uint16_t word_of(Place *p, uint16_t at) { return (uint16_t)(byte_of(p, at) | byte_of(p, (uint16_t)(at + 1)) << 8); }
static uint16_t place_of(Place *p, uint16_t at) { return (uint16_t)(byte_of(p, at) << 8 | byte_of(p, (uint16_t)(at + 1))); }

/* a gain byte as the engine takes it: bit 7 clear a direct level, else the mode in bits 5-7 and the rate in 0-4 */
static SoundGain gain_of(uint8_t b)
{
    SoundGain g;

    g.mode = b & 0x80 ? (uint8_t)(b >> 5) : 0;
    g.value = b & 0x80 ? (uint8_t)(b & 0x1F) : (uint8_t)(b & 0x7F);
    return g;
}

static TrackFlags flags_of(uint8_t b)
{
    TrackFlags f;

    if (b & ~(FLAG_UP_TWO | FLAG_TRIPLETS | FLAG_TIE))
        fail("a flags value $%02X", b);
    f.up_two = (b & FLAG_UP_TWO) != 0;
    f.triplets = (b & FLAG_TRIPLETS) != 0;
    f.tie_next = (b & FLAG_TIE) != 0;
    return f;
}

/* ---- the tracks ---- */

/* the bytes the event at `at` takes, and where it may go next besides on: a jump's or a loop's place (0 none); whether it
   goes on to the event after it */
static unsigned event_size(Place *p, uint16_t at, uint16_t *jump, int *goes_on)
{
    uint8_t b = byte_of(p, at);

    *jump = 0;
    *goes_on = 1;
    if (b >= CMD_NOTE || b < CMD_FLAGS)
        return 1;
    switch (b) {
    case CMD_TEMPO: case CMD_LFO: case CMD_ECHO_SET:
        return 3;
    case CMD_JUMP:
        *jump = place_of(p, (uint16_t)(at + 1));
        *goes_on = 0;
        return 3;
    case CMD_END:
        *goes_on = 0;
        return 1;               /* its value is taken and dropped: not read */
    default:
        if (b >= CMD_LOOP && b < CMD_JUMP) {
            *jump = place_of(p, (uint16_t)(at + 2));
            return 4;
        }
        return 2;
    }
}

/* the event at `at`, made in `*out` (every byte of it set); its jump's event is filled in after */
static void event_read(Place *p, uint16_t at, TrackEvent *out)
{
    TrackEvent *e = out;
    uint8_t b = byte_of(p, at), v = 0;

    memset(e, 0, sizeof *e);
    if (b >= CMD_FLAGS && b < CMD_NOTE && b != CMD_END)    /* the commands with a value */
        v = byte_of(p, (uint16_t)(at + 1));
    if (b >= CMD_NOTE) {
        e->op = TRACK_NOTE;
        e->u.note.length = (uint8_t)(b >> 5);
        e->u.note.semitone = b & 0x1F;
        return;
    }
    switch (b) {
    case CMD_TRIPLETS: e->op = TRACK_TRIPLETS_TOGGLE; break;
    case CMD_TIE: e->op = TRACK_TIE_TOGGLE; break;
    case CMD_DOTTED: e->op = TRACK_DOTTED; break;
    case CMD_UP_TWO: e->op = TRACK_UP_TWO_TOGGLE; break;
    case CMD_FLAGS: e->op = TRACK_FLAGS; e->u.flags = flags_of(v); break;
    case CMD_TEMPO: e->op = TRACK_TEMPO; e->u.tempo = place_of(p, (uint16_t)(at + 1)); break;
    case CMD_GATE: e->op = TRACK_GATE; e->u.value = v; break;
    case CMD_VOLUME: e->op = TRACK_VOLUME; e->u.value = v; break;
    case CMD_INSTRUMENT:
        e->op = TRACK_INSTRUMENT;
        e->u.instrument = v;
        if (v >= SOUND_INSTRUMENTS)
            fail("instrument %u at $%04X", v, at);
        break;
    case CMD_OCTAVE:
        e->op = TRACK_OCTAVE;
        e->u.octave = v;
        if (v > 7)
            fail("octave %u at $%04X", v, at);
        break;
    case CMD_SONG_TRANSPOSE: e->op = TRACK_SONG_TRANSPOSE; e->u.value = v; break;
    case CMD_TRANSPOSE: e->op = TRACK_TRANSPOSE; e->u.value = v; break;
    case CMD_FINE_TUNE: e->op = TRACK_FINE_TUNE; e->u.value = v; break;
    case CMD_SLIDE_RATE: e->op = TRACK_SLIDE_RATE; e->u.value = v; break;
    case CMD_JUMP: e->op = TRACK_JUMP; break;
    case CMD_END: e->op = TRACK_END; break;
    case CMD_PAN: e->op = TRACK_PAN; e->u.pan = (uint8_t)(v + 0x80); break;
    case CMD_SONG_VOLUME: e->op = TRACK_SONG_VOLUME; e->u.value = v; break;
    case CMD_LFO:
        e->op = TRACK_LFO;
        e->u.lfo.setting = v;
        e->u.lfo.value = byte_of(p, (uint16_t)(at + 2));
        if (v > LFO_RATE)       /* the original's stores past these reach the other settings' arrays: no track has one */
            fail("vibrato setting %u at $%04X", v, at);
        break;
    case CMD_ECHO_SET:
        e->op = TRACK_ECHO_SET;
        e->u.echo_set = byte_of(p, (uint16_t)(at + 2));
        if (e->u.echo_set >= SOUND_ECHO_SETS)    /* the sets past 2 would be the song's own bytes */
            fail("echo set %u at $%04X", e->u.echo_set, at);
        break;
    case CMD_ECHO: e->op = TRACK_ECHO; e->u.echo_on = v & 1; break;
    case CMD_RELEASE: e->op = TRACK_RELEASE; e->u.release = gain_of((uint8_t)(v | 0xA0)); break;
    default:
        if (b >= CMD_LOOP && b < CMD_JUMP) {
            e->op = b < CMD_LOOP_LAST ? TRACK_LOOP : TRACK_LOOP_LAST;
            e->u.loop.counter = (uint8_t)((b - CMD_LOOP) & 3);
            if (e->op == TRACK_LOOP)
                e->u.loop.count = v;
            else
                e->u.loop.flags = flags_of(v);
        } else {
            e->op = TRACK_NOTHING;
        }
        break;
    }
}

/* every event the tracks starting at `starts` reach, in place order, into the array from event_count on; each start
   becomes its event's index (SOUND_NO_TRACK when the track is only its end) */
static void tracks_decode(Place *p, uint16_t *starts, int n, const char *what, unsigned which)
{
    static uint8_t reached[0x10000 / 8];
    static uint16_t todo[0x1000];
    static uint16_t at_of[0x10000];     /* each event's place, in order */
    uint32_t first = bank.event_count, count = 0;
    int ntodo = 0;

    memset(reached, 0, sizeof reached);
    for (int i = 0; i < n; i++)
        todo[ntodo++] = starts[i];
    while (ntodo) {
        uint16_t at = todo[--ntodo], jump;
        int goes_on = 1;

        while (goes_on && !(reached[at >> 3] & (1u << (at & 7)))) {
            unsigned size;

            reached[at >> 3] |= (uint8_t)(1u << (at & 7));
            size = event_size(p, at, &jump, &goes_on);
            if (jump && ntodo < (int)(sizeof todo / sizeof todo[0]))
                todo[ntodo++] = jump;
            at = (uint16_t)(at + size);
        }
    }
    for (uint32_t at = 0; at < 0x10000; at++)
        if (reached[at >> 3] & (1u << (at & 7)))
            at_of[count++] = (uint16_t)at;
    if (first + count > EVENTS_MAX) {
        fail("more than %u track events", EVENTS_MAX);
        return;
    }
    for (uint32_t k = 0; k < count; k++) {
        TrackEvent *e = &events[first + k];
        uint16_t jump;
        int goes_on;
        unsigned size = event_size(p, at_of[k], &jump, &goes_on);

        event_read(p, at_of[k], e);
        /* the events go on one after another: a track's next event is the next one here */
        if (goes_on && (k + 1 == count || at_of[k + 1] != (uint16_t)(at_of[k] + size)))
            fail("a track runs on into another event's bytes at $%04X", at_of[k]);
        if (jump) {
            uint32_t lo = 0, hi = count;

            while (lo < hi) {
                uint32_t mid = (lo + hi) / 2;

                if (at_of[mid] < jump)
                    lo = mid + 1;
                else
                    hi = mid;
            }
            if (lo == count || at_of[lo] != jump)
                fail("a jump to $%04X lands inside an event at $%04X", jump, at_of[k]);
            if (e->op == TRACK_JUMP)
                e->u.to = (uint16_t)(first + lo);
            else
                e->u.loop.to = (uint16_t)(first + lo);
        }
    }
    for (int i = 0; i < n; i++) {
        uint32_t k = 0;

        while (at_of[k] != starts[i])
            k++;
        starts[i] = events[first + k].op == TRACK_END ? SOUND_NO_TRACK : (uint16_t)(first + k);
    }
    bank.event_count = first + count;
    if (p->bad)
        fail("%s %u reads past its own data", what, which);
}

/* ---- the bank ---- */

static void tables_decode(void)
{
    Place p = {0};
    int i, k;

    place_add(&p, LIST_DRIVER);
    for (i = 0; i < 7; i++) {
        bank.lengths[0][i] = byte_of(&p, (uint16_t)(AT_LENGTHS + i));
        bank.lengths[1][i] = byte_of(&p, (uint16_t)(AT_LENGTHS_TRIPLET + i));
        bank.lengths[2][i] = byte_of(&p, (uint16_t)(AT_LENGTHS_DOTTED + i));
    }
    for (i = 0; i < 16; i++)
        bank.octave_semitones[i] = byte_of(&p, (uint16_t)(AT_OCTAVES + i));
    for (i = 0; i < 33; i++)
        bank.level_curve[i] = byte_of(&p, (uint16_t)(AT_LEVEL_CURVE + i));
    for (i = 0; i < 22; i++)
        bank.pan_curve[i] = byte_of(&p, (uint16_t)(AT_PAN_CURVE + i));
    for (i = 0; i < 13; i++)
        bank.pitches[i] = word_of(&p, (uint16_t)(AT_PITCHES + 2 * i));
    for (i = 0; i < SOUND_ECHO_SETS; i++) {
        uint16_t at = (uint16_t)(AT_ECHO_SETS + 8 * i);
        EchoSet *e = &bank.echo[i];
        uint8_t fir = byte_of(&p, (uint16_t)(at + 7));

        e->main_left = (int8_t)byte_of(&p, at);
        e->main_right = (int8_t)byte_of(&p, (uint16_t)(at + 1));
        e->left = (int8_t)byte_of(&p, (uint16_t)(at + 2));
        e->right = (int8_t)byte_of(&p, (uint16_t)(at + 3));
        e->delay = byte_of(&p, (uint16_t)(at + 5)) & 0x0F;
        e->feedback = (int8_t)byte_of(&p, (uint16_t)(at + 6));
        for (k = 0; k < 8; k++)
            e->fir[k] = (int8_t)byte_of(&p, (uint16_t)(AT_FIR_SETS + (uint8_t)(fir * 8 + k)));
    }
    if (p.bad)
        fail("the driver's tables are not in list %u", LIST_DRIVER);
}

/* ---- the samples ---- */

static int clamp16(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
static int wrap15(int v) { return (int16_t)(v << 1) >> 1; }

/* four values of a BRR block (header, two data bytes), as the engine decodes them (nshvc's sound.c, decode): `old` and
   `older` the two values before, kept as they go */
static void brr_group(uint8_t header, uint8_t hi, uint8_t lo, int *old, int *older, int *out)
{
    int shift = header >> 4, filter = (header >> 2) & 3;
    unsigned bits = (unsigned)hi << 8 | lo;

    for (int i = 0; i < 4; i++) {
        int nib = (int16_t)(bits << (i * 4)) >> 12, s;

        s = shift <= 12 ? (nib * (1 << shift)) >> 1 : (nib >> 3) * (1 << 11);
        switch (filter) {
        case 1: s += *old + ((-*old) >> 4); break;
        case 2: s += 2 * *old + ((-*old * 3) >> 5) - *older + (*older >> 4); break;
        case 3: s += 2 * *old + ((-*old * 13) >> 6) - *older + ((*older * 3) >> 4); break;
        }
        s = wrap15(clamp16(s));
        out[i] = s;
        *older = *old;
        *old = s;
    }
}

static void brr_block(const uint8_t *b, int *old, int *older, int *out)
{
    for (int g = 0; g < 4; g++)
        brr_group(b[0], b[1 + 2 * g], b[2 + 2 * g], old, older, out + 4 * g);
}

/* the sample's BRR decoded to 16-bit PCM (each value doubled, the engine halving it back), when the engine plays that
   exactly as it plays the BRR: the PCM path ends and loops where the BRR's end block does (so that block must loop, and
   the loop must be at a block), and neither path's decode may depend on what the voice played before. A voice enters a
   sample at its start (a key-on) and at its loop block (from its own end, or from the end of another sample the voice was
   playing when its sample was changed), so those two blocks use no filter. Returns 0 (the sample stays BRR) when it is
   not so. */
static int pcm_make(SoundSample *s, const uint8_t *brr, uint32_t bytes, uint32_t loop)
{
    uint32_t blocks = bytes / BRR_BLOCK, lo = loop / BRR_BLOCK;
    int old = 0, older = 0, v[16];
    uint8_t *pcm;

    if (!bytes || bytes % BRR_BLOCK || (brr[bytes - BRR_BLOCK] & 3) != 3 || loop % BRR_BLOCK || loop >= bytes ||
        (brr[0] & 0x0C) || (brr[loop] & 0x0C))
        return 0;
    pcm = convert_alloc(blocks * 32);
    for (uint32_t b = 0; b < blocks; b++) {
        brr_block(brr + b * BRR_BLOCK, &old, &older, v);
        for (int i = 0; i < 16; i++) {
            pcm[b * 32 + 2 * i] = (uint8_t)(v[i] * 2);
            pcm[b * 32 + 2 * i + 1] = (uint8_t)((v[i] * 2) >> 8);
        }
    }
    s->data = pcm;
    s->bytes = blocks * 32;
    s->loop = lo * 32;
    s->format = SOUND_SAMPLE_PCM16;
    return 1;
}

static void samples_decode(void)
{
    Place p = {0};
    int i, j;

    place_add(&p, LIST_SAMPLES);
    for (i = 0; i < SOUND_INSTRUMENTS; i++) {
        uint16_t at = (uint16_t)(AT_INSTRUMENTS + 6 * i);
        Instrument *n = &bank.instrument[i];
        uint8_t adsr1 = byte_of(&p, (uint16_t)(at + 1)), adsr2 = byte_of(&p, (uint16_t)(at + 2));

        n->sample = byte_of(&p, at);
        n->adsr_on = adsr1 >> 7;
        n->attack = adsr1 & 0x0F;
        n->decay = (adsr1 >> 4) & 7;
        n->sustain_level = adsr2 >> 5;
        n->sustain_rate = adsr2 & 0x1F;
        n->gain = gain_of(byte_of(&p, (uint16_t)(at + 3)));
        n->pitch_scale = word_of(&p, (uint16_t)(at + 4));
        if (n->sample >= SOUND_SAMPLES)
            fail("instrument %u's sample %u", (unsigned)i, n->sample);
    }
    /* each entry of the directory: its BRR blocks from its start to the block with the end flag, looping at its loop point
       (the entries all loop inside their own sample); an entry with the start and loop of an earlier one has none of its own */
    for (i = 0; i < SOUND_SAMPLES; i++) {
        uint16_t start = word_of(&p, (uint16_t)(AT_DIRECTORY + 4 * i)), loop = word_of(&p, (uint16_t)(AT_DIRECTORY + 4 * i + 2));
        SoundSample *s = &bank.sample[i];
        uint32_t bytes = 0, at;
        uint8_t *brr;
        int b;

        for (j = 0; j < i; j++)
            if (word_of(&p, (uint16_t)(AT_DIRECTORY + 4 * j)) == start && word_of(&p, (uint16_t)(AT_DIRECTORY + 4 * j + 2)) == loop)
                break;
        s->same_as = (uint8_t)j;
        if (j != i)
            continue;
        for (b = 0; b < p.blocks; b++)
            if (start >= p.block[b].to && start - p.block[b].to < p.block[b].length)
                break;
        if (b == p.blocks)
            fail("sample %u is not in list %u", (unsigned)i, LIST_SAMPLES);
        at = p.block[b].at + (uint32_t)(start - p.block[b].to);
        while (start - p.block[b].to + bytes + BRR_BLOCK <= p.block[b].length) {
            uint8_t header = cart8(at + bytes);

            bytes += BRR_BLOCK;
            if (header & 1)
                break;
        }
        brr = convert_alloc(bytes);
        for (uint32_t k = 0; k < bytes; k++)
            brr[k] = cart8(at + k);
        if (!pcm_make(s, brr, bytes, loop >= start ? (uint32_t)(loop - start) : 0)) {
            s->data = brr;
            s->bytes = bytes;
            s->loop = loop >= start ? (uint32_t)(loop - start) : 0;
            s->format = SOUND_SAMPLE_BRR;
        }
    }
    if (p.bad)
        fail("the instruments and samples are not in list %u", LIST_SAMPLES);
}

static void effects_decode(void)
{
    Place p = {0};
    uint16_t starts[SOUND_EFFECTS * SOUND_TRACKS];
    int n = 0, i, k;

    place_add(&p, LIST_EFFECTS);
    if (byte_of(&p, AT_EFFECT_COUNT) != SOUND_EFFECTS)
        fail("the effect bank has %u entries, not %u", byte_of(&p, AT_EFFECT_COUNT), SOUND_EFFECTS);
    bank.music_volume = byte_of(&p, AT_MUSIC_VOLUME);
    for (i = 0; i < SOUND_EFFECTS; i++) {
        uint16_t at = place_of(&p, (uint16_t)(AT_EFFECTS + 2 * i));

        if (!at)
            continue;           /* an empty entry */
        bank.effect[i].priority = byte_of(&p, at);
        if (!bank.effect[i].priority)
            fail("effect entry %u is a song", (unsigned)i);
        for (k = 0; k < SOUND_TRACKS; k++)  /* the first place is channel 7's */
            starts[n++] = place_of(&p, (uint16_t)(at + 1 + 2 * k));
    }
    tracks_decode(&p, starts, n, "effect bank", 0);
    n = 0;
    for (i = 0; i < SOUND_EFFECTS; i++)
        if (bank.effect[i].priority)
            for (k = 0; k < SOUND_TRACKS; k++)
                bank.effect[i].track[SOUND_TRACKS - 1 - k] = starts[n++];
}

static void songs_decode(void)
{
    for (int i = 0; i < SOUND_SONGS; i++) {
        Place p = {0};
        uint16_t starts[SOUND_TRACKS];
        unsigned list = LIST_SONG_FIRST + (unsigned)i;

        place_add(&p, list);
        if (p.blocks != 1 || p.block[0].to != AT_SONG) {
            fail("list %u is not a song's", list);
            continue;
        }
        for (int k = 0; k < SOUND_TRACKS; k++)
            starts[k] = place_of(&p, (uint16_t)(AT_SONG + 2 * k));
        tracks_decode(&p, starts, SOUND_TRACKS, "song", (unsigned)i);
        for (int k = 0; k < SOUND_TRACKS; k++)
            bank.song[i][SOUND_TRACKS - 1 - k] = starts[k];
    }
}

void sound_tables_decode(void)
{
    memset(&bank, 0, sizeof bank);          /* (made twice: convert.c's two passes) */
    memset(events, 0, sizeof events);
    bank.events = events;
    bank.event_count = 1;                   /* the first is no track's */
    tables_decode();
    samples_decode();
    effects_decode();
    songs_decode();
}
