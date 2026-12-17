#include "data/pool.h"
#include "data/store.h"

#include "data/game_tables.h"

#define ENTRIES 256

/* each sequence's entries by the byte offset the game steps through it */
#define SEQUENCE_LISTS 16

/* ---- the map's collision tests: four tables of 8 bytes in bank $80 (the
   record's comments say $81; the routines run with DB = $80, and $81:BF0A
   on is code) by a behaviour's low 3 bits, and the tile behaviour tables in
   bank $82: $E000 for the map whose metatiles are in bank $9C, the last 4 KB
   of $E000-$FFFF for the others (TileBehaviourLoad) ---- */

#define BEHAVIOURS 0x1000

/* where each story's tables are */
typedef struct StoryAt { uint16_t frames_addr, gfx_addr, copy_addr, palette_addr, actors_addr; } StoryAt;

/* ---- the opening story and the ending's story: each scene's frames, its
   graphics set, second-table copy and palette, and the actors placed (6
   bytes each in the cartridge: kind, the byte for $07, x word, y word).
   The opening's are in bank $80 at $DA9D, $DAA9, $DAAF, $DAB5 and $DABB,
   the ending's at $DB3F, $DB4B, $DB51, $DB57 and $DB5D. ---- */

typedef struct Story {
    uint16_t frames[ENTRIES];
    OpeningScene scenes[ENTRIES];
    OpeningActor actors[ENTRIES];
} Story;

static Story opening, ending;

/* ---- the scripted figures' pictures, in bank $80 (the traces read them as
   data there, never in $81 or $83), and kind $72's +$08 by the player's
   byte $41 ---- */

static DataRef kind93_picture_list, kind72_picture_list;

static uint8_t kind72_flag_table[ENTRIES];

/* ---- the ending's play-back (game/ending.c, stage_countdown.c), in bank
   $80: by step (4 bytes a step) the amount the window's edges close by (a
   long) and the scroll's change (a word); by stage the frames played and
   how many waits of 63 frames follow. Its text, in bank $A5: the pages
   (words by 2 * page + the page set's offset) and each page's lines'
   tilemap offsets ---- */

static uint32_t ending_wipe[ENTRIES];

static int16_t ending_scroll[ENTRIES];

static uint16_t ending_countdown[ENTRIES];

static uint8_t ending_hold[ENTRIES];

static DataRef ending_pages[ENTRIES], ending_places[ENTRIES];

/* ---- the Genie screen, in bank $80: the wheel's slots' starts ($DA64) and
   ends ($DA6B), the pointer's windows' ends ($DA8F), the prizes' bounds
   ($DA96), and the lamp's tables by phase ---- */

static uint8_t genie_slot_starts[ENTRIES], genie_slot_ends[ENTRIES], genie_pointer_ends[ENTRIES],
    genie_prize_bounds[ENTRIES];

static uint8_t genie_lamps[GENIE_LAMP_FIELDS][ENTRIES];

/* ---- the title menu: its line layouts at $80:CE25 (3 bytes) and its
   mark's places at $80:CE28 (3 words, byte offsets in the text map, kept as
   word indexes); the record's comment puts the layouts in bank $81, but the
   menu runs with DB = $80 and $80:CE25 holds the title's layouts $0E, $10,
   $12. The level select's last stage of each part at $80:CE2E. ---- */

static uint8_t menu_layouts[ENTRIES];

static uint16_t menu_places[ENTRIES];

static uint8_t last_stages[ENTRIES];

/* ---- the story's texts: at $80:FD8D a byte by set, its list's offset from
   there, and the words by offset (an 8-bit index, as the original's) of
   where each text starts in bank $A5. A text is a byte stream the caller
   parses; a place is the original's address in the text's bank, its low 15
   bits the offset in the bank's bytes ---- */

static uint8_t story_lists[ENTRIES];

static uint16_t story_starts[ENTRIES];

static uint32_t story_text_bytes;

static uint8_t *story_text;                     /* the texts' byte streams; story_starts are places in it */

/* ---- the level's value sequences: by number (3 bytes an entry, at $80:CA17)
   a length and the list's place; a list's words name VRAM lists in the same
   bank ---- */

static SequenceList sequence_lists[ENTRIES];

static struct { uint8_t frames; DataRef vram_list; } sequence_entries[SEQUENCE_LISTS][ENTRIES];

/* ---- the map's tile quarters at $80:BA46 (TileChangeQueueQuarter, read
   with DB = $80; the record's comment names bank $81, where the bytes are
   code): per quarter, 8 bytes apart, the VRAM offset (word) and the
   quarter's byte offset in the metatile (word, kept as a word index). The
   other four bytes of each 8 are another table's. ---- */

static TileQuarter tile_quarters[ENTRIES];

static bool tile_walls[8], tile_floors[8], tile_softs[8];

static uint8_t tile_kinds[8];

static uint8_t behaviour_first[BEHAVIOURS], behaviour_others[BEHAVIOURS];

static uint32_t behaviour_first_metatiles;   /* that map's metatiles' place in the pool */

/* ---- the story card: its lists by part at $80:D9F3 (a word a part), its
   texts by number at $80:F3BB (a word each); both and the byte streams they
   point to are in bank $80 (the task runs with DB = $80), a place its
   address there ---- */

static uint16_t card_lists[ENTRIES], card_texts[ENTRIES];

static uint32_t card_bytes;

static uint8_t *card;                           /* the cards' lists and texts, likewise */

/* ---- the opening story and the ending's story ---- */

uint16_t opening_scene_frames(unsigned scene)
{
    return opening.frames[scene % ENTRIES];
}

OpeningScene opening_scene(unsigned scene)
{
    return opening.scenes[scene % ENTRIES];
}

OpeningActor opening_actor(unsigned entry)
{
    return opening.actors[entry % ENTRIES];
}

uint16_t ending_scene_frames(unsigned scene)
{
    return ending.frames[scene % ENTRIES];
}

OpeningScene ending_scene(unsigned scene)
{
    return ending.scenes[scene % ENTRIES];
}

OpeningActor ending_actor(unsigned entry)
{
    return ending.actors[entry % ENTRIES];
}

/* ---- the scripted figures ---- */

DataRef kind93_pictures(void) { return kind93_picture_list; }

DataRef kind72_pictures(void) { return kind72_picture_list; }

uint8_t kind72_flags(uint8_t player_41) { return kind72_flag_table[player_41]; }

/* ---- the ending's play-back and text ---- */

uint32_t ending_wipe_step(uint8_t x) { return ending_wipe[x]; }

int16_t ending_scroll_step(uint8_t x) { return ending_scroll[x]; }

uint16_t ending_stage_frames(uint8_t stage) { return ending_countdown[stage]; }

uint8_t ending_stage_hold(uint8_t stage) { return ending_hold[stage]; }

DataRef ending_text_page(uint8_t x) { return ending_pages[x]; }

DataRef ending_text_places(uint8_t x) { return ending_places[x]; }

/* ---- the Genie screen ---- */

uint8_t genie_slot_start(unsigned slot) { return genie_slot_starts[slot % ENTRIES]; }

uint8_t genie_slot_end(unsigned slot) { return genie_slot_ends[slot % ENTRIES]; }

uint8_t genie_pointer_end(unsigned slot) { return genie_pointer_ends[slot % ENTRIES]; }

uint8_t genie_prize_bound(unsigned i) { return genie_prize_bounds[i % ENTRIES]; }

uint8_t genie_lamp(unsigned phase, GenieLamp field)
{
    return genie_lamps[field][phase % ENTRIES];
}

/* ---- the title menu and the level select ---- */

uint8_t menu_line_layout(unsigned choice) { return menu_layouts[choice % ENTRIES]; }

uint16_t menu_mark_place(unsigned choice) { return menu_places[choice % ENTRIES]; }

uint8_t level_select_last_stage(uint8_t part) { return last_stages[part]; }

/* ---- the story's texts ---- */

uint16_t story_text_start(unsigned set, uint8_t text)
{
    uint8_t list = story_lists[set % ENTRIES];

    return story_starts[(uint8_t)(list + 2 * text)];
}

uint8_t story_text_byte(uint16_t at) { return at < story_text_bytes ? story_text[at] : 0; }

/* ---- the level's value sequences ---- */

SequenceList sequence_list(uint8_t number) { return sequence_lists[number]; }

SequenceEntry sequence_entry(DataRef list, uint8_t index)
{
    SequenceEntry e;

    e.frames = sequence_entries[list.at % SEQUENCE_LISTS][index].frames;
    e.vram_list = sequence_entries[list.at % SEQUENCE_LISTS][index].vram_list;
    return e;
}

/* ---- the map's tile changes ---- */

TileQuarter tile_quarter(unsigned quarter) { return tile_quarters[quarter % ENTRIES]; }

uint16_t metatile_word(DataRef metatiles, uint16_t offset)
{
    return pool16(metatiles.at + offset);
}

/* ---- the map's collision tests ---- */

bool tile_is_wall(uint8_t low3) { return tile_walls[low3 & 7]; }

bool tile_is_floor(uint8_t low3) { return tile_floors[low3 & 7]; }

bool tile_is_soft(uint8_t low3) { return tile_softs[low3 & 7]; }

uint8_t tile_kind(uint8_t low3) { return tile_kinds[low3 & 7]; }

uint16_t probe_word(DataRef list, uint16_t at)
{
    return pool16(list.at + at);
}

uint8_t tile_behaviour_byte(DataRef metatiles, uint16_t i)
{
    const uint8_t *table = metatiles.at == behaviour_first_metatiles ? behaviour_first : behaviour_others;

    return table[i & (BEHAVIOURS - 1)];
}

/* ---- the story card ---- */

uint16_t story_card_list_start(uint8_t part) { return card_lists[part]; }

uint8_t story_card_list_byte(uint16_t at) { return at < card_bytes ? card[at] : 0; }

uint16_t story_card_text_start(uint8_t text) { return card_texts[text]; }

uint8_t story_card_text_byte(uint16_t at) { return at < card_bytes ? card[at] : 0; }

uint16_t story_card_text_word(uint16_t at)
{
    return (uint16_t)(story_card_text_byte(at) | story_card_text_byte((uint16_t)(at + 1)) << 8);
}

/* this file's section of game.dat (store.h) */
void game_tables_store(Store *s)
{
    STORE(s, opening);
    STORE(s, ending);
    STORE(s, kind93_picture_list);
    STORE(s, kind72_picture_list);
    STORE(s, kind72_flag_table);
    STORE(s, ending_wipe);
    STORE(s, ending_scroll);
    STORE(s, ending_countdown);
    STORE(s, ending_hold);
    STORE(s, ending_pages);
    STORE(s, ending_places);
    STORE(s, genie_slot_starts);
    STORE(s, genie_slot_ends);
    STORE(s, genie_pointer_ends);
    STORE(s, genie_prize_bounds);
    STORE(s, genie_lamps);
    STORE(s, menu_layouts);
    STORE(s, menu_places);
    STORE(s, last_stages);
    STORE(s, story_lists);
    STORE(s, story_starts);
    store_list(s, &story_text, 1, &story_text_bytes);
    STORE(s, sequence_lists);
    STORE(s, sequence_entries);
    STORE(s, tile_quarters);
    STORE(s, tile_walls);
    STORE(s, tile_floors);
    STORE(s, tile_softs);
    STORE(s, tile_kinds);
    STORE(s, behaviour_first);
    STORE(s, behaviour_others);
    STORE(s, behaviour_first_metatiles);
    STORE(s, card_lists);
    STORE(s, card_texts);
    store_list(s, &card, 1, &card_bytes);
}
