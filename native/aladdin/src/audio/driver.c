/*
 * driver.c: Aladdin's sound driver as the game's music code (driver.h). The original ran on the SPC700; each routine is
 * named by its @routine line.
 *
 * It ticks every 256 output samples (8 ms). Ticks take turns: one steps the channels (the music's at the song's tempo
 * unless paused, then each effect's at its own) and ends with the key-offs; the next brings the voices up to date (the
 * echo, each keyed voice's envelope) and ends with the key-ons. The game's requests run between ticks.
 *
 * Each voice is given what it plays through the engine: its sample nshvc_voice_sample, its envelope nshvc_voice_adsr or
 * nshvc_voice_gain (the ADSR when it is on, else the gain), its pitch, volume, key-on and key-off, its echo
 * nshvc_voice_options; the whole mix's volume nshvc_sound_volume; the echo nshvc_echo and nshvc_echo_writes (with
 * nshvc_sound_mute and nshvc_sound_noise_rate, which the driver gives 0 each time it gives the echo's writes). The engine
 * is given the same things, in the same order, the original's driver gave its DSP; a part of a voice's envelope changed
 * gives the voice its whole envelope again, and a voice given the same thing again is given it again.
 */
#include <string.h>

#include "audio/driver.h"

#define ECHO_CLEAR_UPDATES 0x20     /* the voices' updates a new echo delay echoes every voice at volume 0 */

Driver d;

/* Output policy is not emulated state: neither it nor the gate belongs in a slot. A
   stolen voice still plays its old note until key-on, not until the effect is queued. */
static int music_muted;
static uint8_t keyed_effects;

static const SoundBank *bank;
static const nshvc_sample *samples;     /* the engine's, by directory entry */

/* the gain a release gives (a linear fall at rate $1E) and the one a key-on gives unless the track sets one (an
   exponential fall at rate $18) */
static const SoundGain RELEASE_GAIN = { NSHVC_GAIN_LINEAR_DOWN, 0x1E };
static const SoundGain KEY_ON_GAIN = { NSHVC_GAIN_EXP_DOWN, 0x18 };

static int is_effect(int c) { return c >= 8; }
static int voice_of(int c) { return c & 7; }
/* a music channel whose voice an effect holds: it counts its notes and leaves the voice alone */
static int held(int c) { return c < 8 && d.voice[c].effect_holds; }

/* ---- the engine ---- */

static void envelope_send(int v)
{
    const Voice *o = &d.voice[v];

    if (o->adsr_on)
        nshvc_voice_adsr((uint32_t)v, o->attack, o->decay, o->sustain_level, o->sustain_rate);
    else
        nshvc_voice_gain((uint32_t)v, (nshvc_gain_mode)o->gain.mode, o->gain.value);
}

static void voice_gain(int v, SoundGain g)
{
    d.voice[v].gain = g;
    envelope_send(v);
}

/* the envelope's first part: whether the ADSR is on, its attack and decay */
static void voice_adsr(int v, uint8_t on, uint8_t attack, uint8_t decay)
{
    d.voice[v].adsr_on = on;
    d.voice[v].attack = attack;
    d.voice[v].decay = decay;
    envelope_send(v);
}

static void send_volume(int v)
{
    int mute = music_muted && !(keyed_effects & (1u << v));
    nshvc_voice_volume((uint32_t)v, mute ? 0 : d.voice[v].left, mute ? 0 : d.voice[v].right);
}

void driver_music_enabled(int on)
{
    if (music_muted == !on)
        return;
    music_muted = !on;
    if (d.ready)
        for (int v = 0; v < DRIVER_VOICES; v++)
            send_volume(v);
}

static void voice_sustain(int v, uint8_t level, uint8_t rate)
{
    d.voice[v].sustain_level = level;
    d.voice[v].sustain_rate = rate;
    envelope_send(v);
}

static void voice_sample(int v, uint8_t s)
{
    d.voice[v].sample = s;
    nshvc_voice_sample((uint32_t)v, samples[s]);
}

static void voice_pitch(int v, uint16_t pitch)
{
    d.voice[v].pitch = pitch;
    nshvc_voice_pitch((uint32_t)v, pitch);
}

static void voice_volume(int v, uint8_t left, uint8_t right)
{
    d.voice[v].left = (int8_t)left;
    d.voice[v].right = (int8_t)right;
    send_volume(v);
}

static void voice_echo(int v, uint8_t on)
{
    if (on != d.voice[v].echo)
        nshvc_voice_options((uint32_t)v, 0, on, 0);
    d.voice[v].echo = on;
}

static void echo_writes(uint8_t on)
{
    d.echo.writes = on;
    nshvc_echo_writes(on);
    nshvc_sound_mute(0);
    nshvc_sound_noise_rate(0);
}

static void echo_send(void)
{
    nshvc_echo(d.echo.delay, d.echo.feedback, d.echo.left, d.echo.right, d.echo.fir);
}

/* ---- the level and pan curves ---- */

/*
 * @routine 85:89D0 CurveShift
 * The level curve at `pos` shifted right `shifts` times: the point at its high byte, plus the fraction (its low byte) of
 * the step to the next.
 */
static uint8_t curve_shift(uint16_t pos, int shifts)
{
    uint8_t i, f, base;

    pos = (uint16_t)(pos >> shifts);
    i = (uint8_t)(pos >> 8);
    f = (uint8_t)pos;
    base = bank->level_curve[i];
    return (uint8_t)(base + (((uint8_t)(bank->level_curve[i + 1] - base) * f) >> 8));
}

/* @routine 85:8985 CurveAt16 */
static uint8_t curve_at16(uint16_t pos) { return curve_shift(pos, 4); }
/* @routine 85:898D CurveAt8 */
static uint8_t curve_at8(uint16_t pos) { return curve_shift(pos, 3); }
/* @routine 85:898B CurveAtY: the curve at y, with a fraction of $FF */
static uint8_t curve_at_y(uint8_t y) { return curve_shift((uint16_t)(y << 8 | 0xFF), 3); }

/* ---- a voice's envelope, instrument, pitch and volume ---- */

/*
 * @routine 85:8218 VoiceAdsr1Set
 * The channel's voice's ADSR off, with the instrument's attack and decay kept, so that the voice's gain takes its
 * envelope over.
 */
static void adsr_off(int c)
{
    voice_adsr(voice_of(c), 0, d.ch[c].attack, d.ch[c].decay);
}

/*
 * @routine 85:8211 VoiceRelease
 * The channel's voice faded out: the gain to a linear fall, then the ADSR off.
 */
static void voice_release(int c)
{
    voice_gain(voice_of(c), RELEASE_GAIN);
    adsr_off(c);
}

/*
 * @routine 85:86C4 VoiceInstrumentFrom
 * Instrument n on the channel: the voice's sample and envelope, the attack and decay the channel keeps for its key-ons,
 * its tuning. (85:86C1 VoiceInstrument is the same for n plus 1.)
 */
static void instrument_set(int c, uint8_t n)
{
    const Instrument *i = &bank->instrument[n];
    Channel *h = &d.ch[c];
    int v = voice_of(c);

    h->adsr_on = i->adsr_on;
    h->attack = i->attack;
    h->decay = i->decay;
    voice_sample(v, i->sample);
    voice_adsr(v, i->adsr_on, i->attack, i->decay);
    voice_sustain(v, i->sustain_level, i->sustain_rate);
    voice_gain(v, i->gain);
    h->pitch_scale = i->pitch_scale;
}

/*
 * @routine 85:8A2E VoicePitchOut
 * The voice's pitch from note `p` (semitone in the high byte): the lowest and highest notes stretched; then the octave's
 * pitches interpolated, shifted to the octave and scaled by the instrument's tuning, its low 4 bits clear.
 */
static void pitch_out(int c, uint16_t p)
{
    const Channel *h = &d.ch[c];
    uint8_t high, low, n, octave, rest, step, shift, ml, mh;
    uint16_t base, w, value, t1, t2, t3, t4, sum, r;

    high = (uint8_t)((p >> 8) - 1);
    low = (uint8_t)p;
    w = (uint16_t)(high << 8 | low);
    if (high >= 0x34)
        w = (uint16_t)(w + (uint8_t)(high - 0x34));
    else if (high < 0x13)
        w = (uint16_t)(w + (0xFF00u | (uint8_t)((uint8_t)(high - 0x13) << 1)));
    high = (uint8_t)(w >> 8);
    low = (uint8_t)w;
    /* the octave, and the semitone in it */
    n = (uint8_t)(high << 1);
    octave = (uint8_t)(n / 0x18);
    rest = (uint8_t)((n % 0x18) / 2);
    base = bank->pitches[rest];
    step = (uint8_t)(bank->pitches[rest + 1] - base);
    value = (uint16_t)(base + ((step * low) >> 8));
    value = (uint16_t)(value << 1);
    shift = (uint8_t)(8 - octave);
    value = shift >= 16 ? 0 : (uint16_t)(value >> shift);
    /* by the tuning, 8.8, as the original's four products */
    ml = (uint8_t)h->pitch_scale;
    mh = (uint8_t)(h->pitch_scale >> 8);
    high = (uint8_t)(value >> 8);
    low = (uint8_t)value;
    t1 = (uint16_t)(mh * high);
    t2 = (uint16_t)(mh * low);
    t3 = (uint16_t)(ml * low);
    t4 = (uint16_t)(ml * high);
    sum = (uint16_t)(t3 + t1);
    r = (uint16_t)(((t4 & 0xFF) << 8 | t2 >> 8) + sum);
    voice_pitch(voice_of(c), r & 0x3FF0);
}

/*
 * @routine 85:89F0 VoicePitchVibrato
 * The pitch with the vibrato: its depth times 24 by the phase (inverted in its second and fourth quarters), added in its
 * first half, taken off in its second.
 */
static void pitch_vibrato(int c)
{
    const Channel *h = &d.ch[c];
    uint16_t depth = (uint16_t)((uint8_t)(h->vibrato_depth << 1) * 0x0C), off;
    uint8_t phase = h->lfo_phase;

    if (h->vibrato_quarter & 1)
        phase = (uint8_t)~phase;
    off = (uint16_t)((uint8_t)(depth >> 8) * phase + (((uint8_t)depth * phase) >> 8));
    pitch_out(c, h->vibrato_quarter & 2 ? (uint16_t)(h->pitch - off) : (uint16_t)(h->pitch + off));
}

/*
 * @routine 85:89E6 VoicePitchSet
 * The voice's pitch: with the vibrato when it has a depth. (85:89EF VoicePitchFrom is the pitch as it is.)
 */
static void pitch_set(int c)
{
    if (d.ch[c].vibrato_depth)
        pitch_vibrato(c);
    else
        pitch_out(c, d.ch[c].pitch);
}

/*
 * @routine 85:89D3 VoicePitchUpdate
 * The pitch again when a slide or vibrato runs. (The original's also did it for a song's detune, which the game never
 * sets.)
 */
static void pitch_update(int c)
{
    if (d.ch[c].slide_on || d.ch[c].vibrato_depth)
        pitch_set(c);
}

/*
 * @routine 85:8914 VoiceVolumeSet
 * The voice's left and right: the tremolo on the level curve; a music channel's by the song's volume and the fade; by
 * the channel's volume; then each side by the pan curve ($14 steps, the middle in mono).
 */
static void volume_set(int c)
{
    const Channel *h = &d.ch[c];
    uint8_t phase = h->lfo_phase, level, scale, pan, side[2], i, base;
    uint16_t at;
    int s;

    if (!(h->vibrato_quarter & 1))
        phase = (uint8_t)~phase;
    level = curve_at8((uint16_t)(0x7E81 - h->tremolo_depth * phase));
    if (!is_effect(c)) {
        uint8_t music = (uint8_t)((level * d.volume) >> 8);
        uint16_t fade = d.fade == FADE_OUT ? d.fade_level : (uint16_t)(0xFFFF - d.fade_level);

        level = (uint8_t)((curve_at16(fade) * music) >> 8);
    }
    scale = (uint8_t)((h->volume * level) >> 8);
    pan = d.mono ? 0x80 : h->pan;
    at = (uint16_t)(pan * 0x14);
    for (s = 1; s >= 0; s--) {
        i = (uint8_t)(at >> 8);
        base = bank->pan_curve[i];
        level = (uint8_t)(base + (((uint8_t)(bank->pan_curve[i + 1] - base) * (uint8_t)at) >> 8));
        side[s] = (uint8_t)((level * scale) >> 8);
        at = (uint16_t)(0x1400 - at);
    }
    voice_volume(voice_of(c), side[0], side[1]);
}

/*
 * @routine 85:8888 VoiceSlide
 * While a note sounds: the vibrato's phase on by its rate (each turn a quarter on), the slide's pitch on by twice its rate
 * until it reaches the note; then, unless an effect holds the voice, its pitch and volume.
 */
static void voice_slide(int c)
{
    Channel *h = &d.ch[c];
    uint16_t sum = (uint16_t)(h->lfo_phase + h->lfo_rate);

    h->lfo_phase = (uint8_t)sum;
    if (sum > 0xFF)
        h->vibrato_quarter = (h->vibrato_quarter + 1) & 3;
    if (h->slide_on) {
        uint8_t step = (uint8_t)(h->slide_rate << 1);
        uint16_t p = h->pitch;
        int reached;

        if (!h->slide_up) {
            reached = p < step;
            p = (uint16_t)(p - step);
            if (!reached)
                reached = p < h->target;
        } else {
            p = (uint16_t)(p + step);
            reached = p >= h->target;
        }
        if (reached) {
            h->slide_on = 0;
            p = h->target;
        }
        h->pitch = p;
    }
    if (held(c))
        return;
    pitch_update(c);
    volume_set(c);
}

/* ---- channels ---- */

/*
 * @routine 85:87A4 VoiceSfxMark
 * An effect's voice marked to get the music's instrument back, when its music channel has one.
 */
static void voice_sfx_mark(int c)
{
    int v = voice_of(c);

    if (d.ch[v].instrument)
        d.voice[v].restore = 1;
}

/*
 * @routine 85:8799 VoiceStop
 * An effect's channel stopped: its priority cleared, its voice released and keyed off, and given back to the music.
 */
static void voice_stop(int c)
{
    d.ch[c].priority = 0;
    voice_release(c);
    d.voice[voice_of(c)].key_off = 1;
    voice_sfx_mark(c);
}

/*
 * @routine 85:876E VoiceFlagsSet
 * Two octaves up, the triplets and the tie, set.
 */
static void flags_set(Channel *h, TrackFlags f)
{
    h->up_two = f.up_two;
    h->triplets = f.triplets;
    h->tie_next = f.tie_next;
}

/*
 * @routine 85:86FF SeqLoop
 * A loop: TRACK_LOOP starts its counter at its count, or counts it down, and goes back while it runs; TRACK_LOOP_LAST goes
 * to its event only on the counter's last pass, setting the flags. (85:8751 SeqLoopSkip goes on.)
 */
static void seq_loop(Channel *h, const TrackEvent *e)
{
    uint8_t *count = &h->loops[e->u.loop.counter];

    if (e->op == TRACK_LOOP) {
        if (!*count) {
            *count = e->u.loop.count;
        } else if (!--*count) {
            return;
        }
    } else {
        if ((uint8_t)(*count - 1))
            return;
        *count = 0;
        flags_set(h, e->u.loop.flags);
    }
    h->next = e->u.loop.to;
}

static void echo_setup(uint8_t set);

/* One command of the channel's track. Returns 1 when the track ended. */
static int command_run(int c, const TrackEvent *e)
{
    Channel *h = &d.ch[c];
    int v = voice_of(c);

    switch (e->op) {
    /* @routine 85:866E SeqCmd00 */
    case TRACK_TRIPLETS_TOGGLE: h->triplets ^= 1; break;
    /* @routine 85:8672 SeqCmd01 */
    case TRACK_TIE_TOGGLE: h->tie_next ^= 1; break;
    /* @routine 85:8676 SeqCmd02 */
    case TRACK_DOTTED: h->dotted = 1; break;
    /* @routine 85:867C SeqCmd03 */
    case TRACK_UP_TWO_TOGGLE: h->up_two ^= 1; break;
    case TRACK_FLAGS: flags_set(h, e->u.flags); break;
    /* @routine 85:8683 SeqCmd05: an effect's own tempo, or the song's */
    case TRACK_TEMPO:
        if (is_effect(c)) {
            h->tempo = e->u.tempo;
            h->tempo_count = 0;
        } else {
            d.tempo = e->u.tempo;
            d.tempo_count = 0;
        }
        break;
    /* @routine 85:869E SeqCmd06 */
    case TRACK_GATE: h->gate_fraction = e->u.value; break;
    /* @routine 85:86A2 SeqCmd07: the volume on the curve; a song's scaled by the bank's level for the music */
    case TRACK_VOLUME: {
        uint8_t level = curve_at_y(e->u.value);

        if (!is_effect(c))
            level = (uint8_t)((level * curve_at_y(bank->music_volume)) >> 8);
        h->volume = level;
        break;
    }
    /* @routine 85:86B7 SeqCmd08: the instrument; a music channel keeps it, to give it back when an effect leaves */
    case TRACK_INSTRUMENT:
        if (is_effect(c)) {
            instrument_set(c, e->u.instrument);
        } else {
            h->instrument = (uint8_t)(e->u.instrument + 1);
            if (!held(c))
                instrument_set(c, e->u.instrument);
        }
        break;
    /* @routine 85:86F9 SeqCmd09 */
    case TRACK_OCTAVE: h->octave = e->u.octave; break;
    /* @routine 85:8704 SeqCmd0A */
    case TRACK_SONG_TRANSPOSE:
        if (!is_effect(c))
            d.transpose = e->u.value;
        break;
    /* @routine 85:870A SeqCmd0B */
    case TRACK_TRANSPOSE: h->transpose = e->u.value; break;
    /* @routine 85:870E SeqCmd0C */
    case TRACK_FINE_TUNE: h->fine_tune = e->u.value; break;
    /* @routine 85:8712 SeqCmd0D */
    case TRACK_SLIDE_RATE: h->slide_rate = e->u.value; break;
    /* @routine 85:8716 SeqCmd0E, 85:871A SeqCmd0F, 85:871E SeqCmd10, 85:8722 SeqCmd11 (and $12-$15) */
    case TRACK_LOOP:
    case TRACK_LOOP_LAST:
        seq_loop(h, e);
        break;
    /* @routine 85:8758 SeqCmd16 */
    case TRACK_JUMP: h->next = e->u.to; break;
    /* @routine 85:8779 SeqCmd17: the track's end */
    case TRACK_END:
        if (is_effect(c)) {
            d.voice[v].effect_holds = 0;
            d.voice[v].effect_echo = 0;
            voice_stop(c);
            return 1;
        }
        h->next = SOUND_NO_TRACK;
        h->instrument = 0;
        if (!held(c)) {
            voice_release(c);
            d.voice[v].key_off = 1;
        }
        return 1;
    /* @routine 85:87B4 SeqCmd18 */
    case TRACK_PAN: h->pan = e->u.pan; break;
    /* @routine 85:87BB SeqCmd19 */
    case TRACK_SONG_VOLUME:
        if (!is_effect(c))
            d.volume = curve_at_y(e->u.value);
        break;
    /* @routine 85:87C5 SeqCmd1A: the vibrato's depth, the tremolo's depth or their rate */
    case TRACK_LFO:
        if (e->u.lfo.setting == LFO_VIBRATO_DEPTH)
            h->vibrato_depth = e->u.lfo.value;
        else if (e->u.lfo.setting == LFO_TREMOLO_DEPTH)
            h->tremolo_depth = e->u.lfo.value;
        else
            h->lfo_rate = e->u.lfo.value;
        break;
    /* @routine 85:87EB SeqCmd1B: the echo set, when it is not the one in use */
    case TRACK_ECHO_SET:
        if (e->u.echo_set != d.echo_set) {
            d.echo_set = e->u.echo_set;
            echo_setup(d.echo_set);
        }
        break;
    /* @routine 85:88A0 SeqCmd1C: the voice's echo on or off */
    case TRACK_ECHO:
        if (is_effect(c))
            d.voice[v].effect_echo = e->u.echo_on;
        else
            d.voice[v].music_echo = e->u.echo_on;
        break;
    /* @routine 85:88BA SeqCmd1D */
    case TRACK_RELEASE: h->key_on_gain = e->u.release; break;
    default: break;
    }
    return 0;
}

/*
 * A note (or a rest): its time, its pitch with the slide from the last note, its key-on unless tied, and its gate.
 */
static void note(int c, const TrackEvent *e)
{
    Channel *h = &d.ch[c];
    int v = voice_of(c);
    uint8_t y = (uint8_t)(e->u.note.length - 1), length, semitone, high, low;
    uint16_t p, start;

    if (!h->dotted && !h->triplets) {
        length = bank->lengths[0][y];
    } else if (!h->dotted) {
        length = bank->lengths[1][y];
    } else {
        h->dotted = 0;
        length = bank->lengths[2][y];
    }
    h->time = (uint8_t)(h->time + length);
    if (!e->u.note.semitone)
        return;
    semitone = (uint8_t)(e->u.note.semitone + bank->octave_semitones[h->octave + 8 * h->up_two]);
    if (!is_effect(c))
        semitone = (uint8_t)(semitone + d.transpose);
    semitone = (uint8_t)(semitone + h->transpose);
    p = (uint16_t)((semitone << 8) + (int8_t)h->fine_tune);
    high = (uint8_t)(p >> 8);
    low = (uint8_t)p;
    if (high >= 0x61)
        high = 0x60;
    p = (uint16_t)(high << 8 | low);
    /* the slide from the last note, when the channel slides and the semitone changes */
    h->slide_on = 0;
    start = p;
    if (h->slide_rate) {
        uint8_t last = (uint8_t)(h->target >> 8);

        if (last && last != high) {
            h->slide_up = last < high;
            h->slide_on = 1;
            start = h->target;
        }
    }
    h->target = p;
    h->pitch = start;
    /* the key-on, unless tied */
    if (!h->tied) {
        if (h->vibrato_restart) {
            h->vibrato_quarter = 0;
            h->lfo_phase = 0;
        }
        if (is_effect(c)) {
            d.voice[v].effect_key_on = 1;
            d.voice[v].key_off = 1;
            voice_release(c);
        } else if (!held(c)) {
            d.voice[v].music_key_on = 1;
            d.voice[v].key_off = 1;
            voice_release(c);
        }
    }
    /* a voice an effect holds is left as the effect has it */
    if (!held(c)) {
        pitch_set(c);
        volume_set(c);
    }
    /* the next note's tie to this one; the gate, none when tied */
    h->tied = h->tie_next;
    h->gate = h->tied ? 0 : (uint16_t)(h->time * h->gate_fraction);
}

/*
 * @routine 85:84AE VoiceTick
 * One tick of a channel, `advance` tempo units (`step` whole steps): its note's gate and time; while the note sounds, its
 * slide; when its time runs out, its track's events up to its next note.
 */
static void voice_tick(int c, uint16_t advance, uint8_t step)
{
    Channel *h = &d.ch[c];

    if (h->time) {
        if (h->gate) {
            if (h->gate <= advance) {
                if (!held(c))
                    adsr_off(c);
                h->gate = 0;
            } else {
                h->gate = (uint16_t)(h->gate - advance);
            }
        }
        if (h->time > step) {
            h->time = (uint8_t)(h->time - step);
            if (h->time < 0xC1) {
                voice_slide(c);
                return;
            }
        } else {
            h->time = (uint8_t)(h->time - step);
        }
    }
    for (;;) {
        /* @routine 85:861D TrackByte */
        const TrackEvent *e = &bank->events[h->next++];

        if (e->op == TRACK_NOTE) {
            note(c, e);
            return;
        }
        if (command_run(c, e))
            return;
    }
}

/* ---- the echo ---- */

/*
 * @routine 85:8850 EchoOff
 * Echo volume 0, no voice echoed, echo writes off.
 */
static void echo_off(void)
{
    d.echo.left = d.echo.right = 0;
    echo_send();
    for (int v = 0; v < DRIVER_VOICES; v++)
        voice_echo(v, 0);
    echo_writes(0);
}

/*
 * @routine 85:880D EchoSetup
 * Echo set `set`: the main volume, the echo off, the delay (the settling counted from the old delay's length), the
 * feedback and the filter (85:8869 EchoFirSet). The echo's volume is given once it has settled.
 */
static void echo_setup(uint8_t set)
{
    const EchoSet *s = &bank->echo[set];
    int16_t count;

    nshvc_sound_volume(s->main_left, s->main_right);
    echo_off();
    count = (int16_t)-(d.echo.delay + 2);
    if (d.echo_count < 0)
        count = (int16_t)(count + d.echo_count);
    d.echo_count = count;
    d.echo.delay = s->delay;
    d.echo_clear_end = (int16_t)(d.echo_clear_end + ECHO_CLEAR_UPDATES);
    d.echo.feedback = s->feedback;
    memcpy(d.echo.fir, s->fir, sizeof d.echo.fir);
    echo_send();
}

/* ---- the requests ---- */

/*
 * @routine 85:83F6 VoicesReleaseFree
 * Each voice no effect holds released and keyed off.
 */
static void voices_release_free(void)
{
    for (int v = 7; v >= 0; v--) {
        if (!d.voice[v].effect_holds) {
            voice_release(v);
            d.voice[v].key_off = 1;
        }
    }
    for (int v = 0; v < DRIVER_VOICES; v++)
        d.voice[v].music_key_on = d.voice[v].restore = 0;
}

/*
 * @routine 85:8346 SequencerReset
 * Request $F2: the music's channels cleared and their voices released. (85:835C PageClear50 is the clearing.)
 */
static void sequencer_reset(void)
{
    voices_release_free();
    for (int v = 0; v < DRIVER_VOICES; v++)
        d.voice[v].music_echo = 0;
    memset(d.ch, 0, 8 * sizeof d.ch[0]);
}

/*
 * @routine 85:8442 FadeClear
 * (85:8448 FadeSet sets the level and step.)
 */
static void fade_clear(void)
{
    d.fade_level = 0;
    d.fade_speed = 0;
    d.fade = FADE_NONE;
}

/*
 * @routine 85:8410 FadeStart
 * Requests $F5 (out) and $F6 (in) at `speed`: none when it already runs that way; 0 clears it; turned round, it goes on
 * from where it had got to.
 */
static void fade_start(uint8_t way, uint16_t speed)
{
    uint8_t was = d.fade != FADE_NONE;

    if (way == d.fade)
        return;
    if (!speed) {
        fade_clear();
        return;
    }
    d.fade_speed = speed;
    d.fade = way;
    d.fade_level = was ? (uint16_t)(0xFFFF - d.fade_level) : 0;
}

/*
 * @routine 85:836D SongStartKeep
 * The loaded song from its start: the music reset, its transpose and fade cleared, its volume full; each of its tracks
 * given to its channel. (85:8364 SoundCmdFA and 85:8367 SoundCmdFB start the loaded song.)
 */
static void song_start(void)
{
    sequencer_reset();
    d.transpose = 0;
    d.volume = 0xFF;
    fade_clear();
    if (d.song == DRIVER_NO_SONG)
        return;
    for (int x = 7; x >= 0; x--) {
        uint16_t track = bank->song[d.song][x];

        if (track != SOUND_NO_TRACK) {
            d.ch[x].next = track;
            d.ch[x].vibrato_restart = 1;
            d.ch[x].key_on_gain = KEY_ON_GAIN;
            d.ch[x].pan = 0x80;
        }
    }
}

/*
 * @routine 85:825B SoundCommand (below $F0)
 * Effect `n` (taken off the bank's count until it is below it): its tracks take the effect channels whose own effect's
 * priority is not above its own. (85:82E1 VoiceStateClear clears a channel taken.)
 */
static void sound_start(uint8_t n)
{
    const SoundEffect *e;

    while (n >= SOUND_EFFECTS)
        n = (uint8_t)(n - SOUND_EFFECTS);
    e = &bank->effect[n];
    if (!e->priority)
        return;
    for (int v = 7; v >= 0; v--) {
        int c = 8 + v;
        Channel *h = &d.ch[c];

        if (e->track[v] == SOUND_NO_TRACK || e->priority < h->priority)
            continue;
        d.voice[v].effect_holds = 1;
        d.voice[v].effect_echo = 0;
        d.voice[v].music_key_on = 0;
        memset(h, 0, sizeof *h);
        voice_release(c);
        h->priority = e->priority;
        h->next = e->track[v];
        h->vibrato_restart = 1;
        h->key_on_gain = KEY_ON_GAIN;
        h->pan = 0x80;
    }
}

/*
 * @routine 85:832D SoundCmdF1
 * Request $F1: every effect stopped.
 */
static void effects_stop(void)
{
    for (int v = 7; v >= 0; v--)
        if (d.voice[v].effect_holds)
            voice_stop(8 + v);
    for (int v = 0; v < DRIVER_VOICES; v++)
        d.voice[v].effect_holds = d.voice[v].effect_key_on = d.voice[v].effect_echo = 0;
}

/*
 * @routine 85:832A SoundStopAll
 * Request $F0: the music and every effect stopped.
 */
static void stop_all(void)
{
    sequencer_reset();
    effects_stop();
}

/*
 * @routine 85:83E0 SoundCmdF4
 * Request $F4: the music goes on; each voice no effect holds gets its instrument back. (85:83DC SoundCmdF3, request $F3,
 * pauses it.)
 */
static void music_go_on(void)
{
    d.music_paused = 0;
    for (int v = 0; v < DRIVER_VOICES; v++)
        d.voice[v].music_key_on = 0;
    for (int v = 7; v >= 0; v--)
        if (!d.voice[v].effect_holds)
            voice_sfx_mark(8 + v);
}

/*
 * A request from the game (sound.h): below $F0 an effect, $F0 and up the driver's own; `speed` a fade's.
 * (85:83AE SoundCmdFC and 85:83D6 SoundCmdFD, the tempo offset and the detune, took their value from a port the game
 * leaves 0, and a song's start clears both: they are always 0 and not kept.)
 */
void driver_request(uint8_t command, uint8_t speed)
{
    if (!d.ready)
        return;
    if (command < 0xF0) {
        sound_start(command);
        return;
    }
    switch (command) {
    case 0xF0: stop_all(); break;
    case 0xF1: effects_stop(); break;
    case 0xF2: sequencer_reset(); break;
    case 0xF3: d.music_paused = 1; voices_release_free(); break;
    case 0xF4: music_go_on(); break;
    /* @routine 85:8413 SoundCmdF5, 85:8417 SoundCmdF6: the speed is the level's steps a tick, /256 */
    case 0xF5: fade_start(FADE_OUT, (uint16_t)(speed << 8)); break;
    case 0xF6: fade_start(FADE_IN, (uint16_t)(speed << 8)); break;
    /* @routine 85:844D SoundCmdF7, 85:8450 SoundCmdF8: stereo, mono */
    case 0xF7: d.mono = 0; break;
    case 0xF8: d.mono = 1; break;
    case 0xF9: stop_all(); break;   /* @routine 85:8453 SoundUpload: everything stops (a load) */
    case 0xFB: song_start(); break;
    default: break;
    }
}

/*
 * @routine 85:8453 SoundUpload, 85:8364 SoundCmdFA
 * A song played (SongPlay): everything stopped, as the original's load stopped it, then the song from its start.
 */
void driver_song(uint8_t song)
{
    if (!d.ready)
        return;
    stop_all();
    if (song != DRIVER_NO_SONG)
        d.song = song;
    song_start();
}

/* ---- the start and the ticks ---- */

/*
 * @routine 85:80BD SoundDriverStart (its start)
 * The driver's state cleared; 85:8222 DspSetup: no pitch modulation, no noise, each voice on the first sample, then echo
 * set 0.
 */
void driver_start(const SoundBank *b, const nshvc_sample *s)
{
    keyed_effects = 0;
    memset(&d, 0, sizeof d);
    bank = b;
    samples = s;
    d.song = DRIVER_NO_SONG;
    for (int v = 0; v < DRIVER_VOICES; v++) {
        nshvc_voice_options((uint32_t)v, 0, 0, 0);
        voice_sample(v, 0);
    }
    echo_setup(0);
    d.ready = 1;
}

/*
 * driver_reapply: after a snapshot put the driver's state in (music.c): the engine's voices, echo and mix given everything
 * the driver last gave them, since the driver gives only what changes and the engine holds what some other state left.
 * Every voice is keyed off: a note that was sounding is silent until the next (FRAMERATE.md 10.2).
 */
void driver_reapply(void)
{
    const EchoSet *s = &bank->echo[d.echo_set];

    keyed_effects = 0;
    for (int v = 0; v < DRIVER_VOICES; v++)
        if (d.voice[v].effect_holds)
            keyed_effects |= (uint8_t)(1u << v);
    for (int v = 0; v < DRIVER_VOICES; v++) {
        const Voice *o = &d.voice[v];

        nshvc_voice_key_off((uint32_t)v);
        nshvc_voice_options((uint32_t)v, 0, o->echo, 0);
        nshvc_voice_sample((uint32_t)v, samples[o->sample]);
        envelope_send(v);
        nshvc_voice_pitch((uint32_t)v, o->pitch);
        send_volume(v);
    }
    nshvc_sound_volume(s->main_left, s->main_right);
    echo_send();
    nshvc_echo_writes(d.echo.writes);
    nshvc_sound_mute(0);
    nshvc_sound_noise_rate(0);
}

/* The ticks that bring the voices up to date: the echo (or its settling), each keyed or restored voice's envelope (or its
   music instrument again), the key-ons. */
static void voices_update(void)
{
    uint8_t key_on[DRIVER_VOICES], effects = 0;

    if (d.echo_count != d.echo_clear_end) {
        /* settling after a new delay: once the old delay has passed, echo writes on and every voice echoed, at volume 0 */
        if (d.echo_count >= 0) {
            echo_writes(1);
            for (int v = 0; v < DRIVER_VOICES; v++)
                voice_echo(v, 1);
        }
        d.echo_count++;
    } else {
        const EchoSet *s = &bank->echo[d.echo_set];

        for (int v = 0; v < DRIVER_VOICES; v++)
            voice_echo(v, (uint8_t)((!d.voice[v].effect_holds && d.voice[v].music_echo) || d.voice[v].effect_echo));
        d.echo.left = s->left;
        d.echo.right = s->right;
        echo_send();
    }
    for (int x = 7; x >= 0; x--) {
        Voice *o = &d.voice[x];

        key_on[x] = o->music_key_on || o->effect_key_on;
        if (o->effect_key_on) {
            effects |= (uint8_t)(1u << x);
            voice_gain(x, d.ch[8 + x].key_on_gain);
            voice_adsr(x, d.ch[8 + x].adsr_on, d.ch[8 + x].attack, d.ch[8 + x].decay);
        } else if (o->restore) {
            instrument_set(x, (uint8_t)(d.ch[x].instrument - 1));
        } else if (o->music_key_on) {
            voice_gain(x, d.ch[x].key_on_gain);
            voice_adsr(x, d.ch[x].adsr_on, d.ch[x].attack, d.ch[x].decay);
        }
        o->effect_key_on = o->restore = o->music_key_on = 0;
    }
    for (int v = 0; v < DRIVER_VOICES; v++) {
        uint8_t bit = (uint8_t)(1u << v);

        if (!key_on[v])
            continue;
        if ((keyed_effects ^ effects) & bit) {
            keyed_effects ^= bit;
            if (music_muted)
                send_volume(v);
        }
        nshvc_voice_key_on((uint32_t)v, samples[d.voice[v].sample]);
    }
}

/*
 * @routine 85:80BD SoundDriverStart (its loop's tick)
 * One tick of the driver.
 */
void driver_tick(void)
{
    uint16_t sum;

    if (!d.ready)
        return;
    if (d.voices_due) {
        d.voices_due = 0;
        voices_update();
        return;
    }
    d.voices_due = 1;
    if (!d.music_paused) {
        /* the music, at the song's tempo as the tick starts (a track's tempo change counts from the next) */
        uint16_t advance = d.tempo;

        sum = (uint16_t)(d.tempo_count + advance);
        d.tempo_count = (uint8_t)sum;
        for (int x = 7; x >= 0; x--)
            if (d.ch[x].next != SOUND_NO_TRACK)
                voice_tick(x, advance, (uint8_t)(sum >> 8));
        /* the fade */
        if ((uint32_t)d.fade_speed + d.fade_level > 0xFFFF) {
            d.fade_speed = 0;
            d.fade_level = 0xFFFF;
        } else {
            d.fade_level = (uint16_t)(d.fade_speed + d.fade_level);
        }
    }
    /* the effects, each at its own tempo */
    for (int x = 7; x >= 0; x--) {
        Channel *h = &d.ch[8 + x];

        if (d.voice[x].effect_holds) {
            sum = (uint16_t)(h->tempo_count + h->tempo);
            h->tempo_count = (uint8_t)sum;
            voice_tick(8 + x, h->tempo, (uint8_t)(sum >> 8));
        }
    }
    for (int v = 0; v < DRIVER_VOICES; v++) {
        if (d.voice[v].key_off)
            nshvc_voice_key_off((uint32_t)v);
        d.voice[v].key_off = 0;
    }
}
