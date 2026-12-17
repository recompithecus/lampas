/*
 * sound_tables.c: the sound's tables (sound_tables.h), read from game.dat as they lie in memory: the converter
 * (tools/convert/sound_tables.c) made them from the cartridge's upload lists, the tracks as typed events and each sample
 * as the engine plays it. Nothing is decoded here.
 */
#include "data/sound_tables.h"
#include "data/store.h"

static SoundBank bank;

void sound_tables_store(Store *s)
{
    STORE(s, bank.lengths);
    STORE(s, bank.octave_semitones);
    STORE(s, bank.level_curve);
    STORE(s, bank.pan_curve);
    STORE(s, bank.pitches);
    STORE(s, bank.music_volume);
    STORE(s, bank.echo);
    STORE(s, bank.instrument);
    for (int i = 0; i < SOUND_SAMPLES; i++) {
        STORE(s, bank.sample[i].loop);
        STORE(s, bank.sample[i].format);
        STORE(s, bank.sample[i].same_as);
        store_list(s, &bank.sample[i].data, 1, &bank.sample[i].bytes);
    }
    STORE(s, bank.effect);
    STORE(s, bank.song);
    store_list(s, &bank.events, sizeof(TrackEvent), &bank.event_count);
}

const SoundBank *sound_bank(void)
{
    return &bank;
}
