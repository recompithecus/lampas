/*
 * game_tables.h: the screens' tables from the cartridge (game/), read
 * through data/ (data.h). Owned by the stage 4 system session.
 */
#ifndef ALADDIN_GAME_TABLES_H
#define ALADDIN_GAME_TABLES_H

#include <stdbool.h>
#include <stdint.h>

#include "data/data.h"

/* ---- the opening story (game/opening_story.c) ---- */

#define OPENING_SCENES 6
#define OPENING_ACTORS 22

typedef struct OpeningScene {
    uint8_t gfx_set;            /* its packed graphics set; 0 none of its own */
    uint8_t copy;               /* its entry of the second VRAM copy table (the record's X / 7) */
    uint8_t palette;            /* its palette set */
} OpeningScene;

typedef struct OpeningActor {
    uint8_t kind;               /* the actor's kind */
    uint8_t spawn_byte;         /* its $07 */
    uint16_t x, y;              /* its place, pixels */
} OpeningActor;

uint16_t opening_scene_frames(unsigned scene);  /* the frames scene 0-5 runs */
OpeningScene opening_scene(unsigned scene);     /* scene 0-5 */
OpeningActor opening_actor(unsigned entry);     /* entry 0-21 */

/* ---- the ending's story (game/story_scenes.c): the same forms, from the tables at $80:DB3F-$DB5D ---- */

#define ENDING_SCENES 6
uint16_t ending_scene_frames(unsigned scene);   /* the frames scene 0-5 runs */
OpeningScene ending_scene(unsigned scene);      /* scene 0-5 */
OpeningActor ending_actor(unsigned entry);      /* entry 0-7: kind 0 is the player */

/* ---- the Genie screen (game/genie_screen.c): its wheel's slots and the lamp's zoom, in bank $80 ---- */

typedef enum {
    GENIE_LAMP_START,           /* $DA73 by phase: the zoom's first value ($AA) */
    GENIE_LAMP_LIMIT,           /* $DA77: the zoom's limit */
    GENIE_LAMP_WAIT,            /* $DA79: frames before the scale resets */
    GENIE_LAMP_ZOOM_STEP,       /* $DA7B: the step ($10 of the record's scratch) */
    GENIE_LAMP_RISE,            /* $DA7D: added to the zoom each frame */
    GENIE_LAMP_SPEED_0,         /* $DA7F, $DA83, $DA87: the count's speed, low byte first, by phase */
    GENIE_LAMP_SPEED_1,
    GENIE_LAMP_SPEED_2,
    GENIE_LAMP_ACCEL,           /* $DA8B: the speed's step */
    GENIE_LAMP_FIELDS
} GenieLamp;
uint8_t genie_lamp(unsigned phase, GenieLamp field);    /* phase 0-3 */
uint8_t genie_slot_start(unsigned slot);        /* the wheel's angle at which slot 0-6 starts ($DA64) */
uint8_t genie_slot_end(unsigned slot);          /* the angle slot 0-7's end is compared with ($DA6B) */
uint8_t genie_pointer_end(unsigned slot);       /* the angle the pointer's window of slot 0-6 ends at ($DA8F) */
uint8_t genie_prize_bound(unsigned i);          /* the angle below which prize i 0-6 is given ($DA96) */

/* ---- the scripted figures (game/scene_figures.c) ---- */

DataRef kind93_pictures(void);          /* kind $93's picture list */
DataRef kind72_pictures(void);          /* kind $72's */
uint8_t kind72_flags(uint8_t player_41);    /* kind $72's +$08 by the player's byte $41 ($D6B3 +) */

/* ---- the ending's play-back and text (game/ending.c) ---- */

uint32_t ending_wipe_step(uint8_t x);       /* the window's edges' closing amount of the step at byte offset x (4 a step) */
int16_t ending_scroll_step(uint8_t x);      /* the scroll's change of the step at byte offset x */
uint16_t ending_stage_frames(uint8_t stage);    /* the frames stage 0-$0C is played (the countdown) */
uint8_t ending_stage_hold(uint8_t stage);   /* the waits of 63 frames after the stage's scroll */
DataRef ending_text_page(uint8_t x);        /* the page the word at byte x of the page table names (x = 2 * page + $0E for the timed ones) */
DataRef ending_text_places(uint8_t x);      /* its list of places */

/* ---- the title's menu (game/menu_mark.c, menu_mark_draw.c) ---- */

#define MENU_CHOICES 3

uint8_t menu_line_layout(unsigned choice);      /* the text layout of choice 0-2's line */
uint16_t menu_mark_place(unsigned choice);      /* the text map's word index of choice 0-2's mark */

/* ---- the story's texts (game/story_text.c) ---- */

/* where text `text` of set `set` (0 the opening story's, 1 the later
   scenes') starts, as a place story_text_byte reads from */
uint16_t story_text_start(unsigned set, uint8_t text);
/* the text's byte at place `at`: a character (below $FB), a code ($FB place,
   $FC palette, $FD wait, $FE page, $FF next row), or 0, its end; the codes'
   bytes follow at at + 1 on */
uint8_t story_text_byte(uint16_t at);

/* ---- the level's value sequences (level/sequences.c) ---- */

typedef struct SequenceList {
    uint8_t length;             /* its length in bytes, 3 an entry */
    uint8_t pad[3];
    DataRef list;
} SequenceList;
typedef struct SequenceEntry {
    uint8_t frames;             /* frames the word is held; bit 7 set: the list ends here */
    DataRef vram_list;          /* the word: the VRAM list it names */
} SequenceEntry;
SequenceList sequence_list(uint8_t number);     /* number: the table's offset, 3 an entry */
SequenceEntry sequence_entry(DataRef list, uint8_t index);  /* index: the entry's offset in the list */

/* ---- the map's tile changes (map/tile_changes.c) ---- */

/* a map tile's quarter (its 8 x 8 tiles: 0 top left, 1 top right, 2 bottom
   left, 3 bottom right), as TileChangeQueueQuarter writes it */
typedef struct TileQuarter {
    int16_t vram_offset;        /* from the VRAM word of the tile's bottom right quarter */
    uint8_t place;              /* its word in the metatile: 0-3 */
    uint8_t pad;
} TileQuarter;
TileQuarter tile_quarter(unsigned quarter);     /* quarter 0-3 */
/* the word `offset` bytes into the metatiles `metatiles` names (from the
   start of their bank, level_metatiles in data.h) */
uint16_t metatile_word(DataRef metatiles, uint16_t offset);

/* ---- the level select (game/level_select.c) ---- */
uint8_t level_select_last_stage(uint8_t part);          /* by part (0-6): its last stage ($80:CE2E) */

/* ---- the story card between acts (game/story_card.c) ---- */

/* part 1-7's list of commands (the record's offset in bank $80), and a
   byte of any list or text at an offset */
uint16_t story_card_list_start(uint8_t part);
uint8_t story_card_list_byte(uint16_t at);
uint16_t story_card_text_start(uint8_t text);       /* text 0 up: where its lines are, for story_card_text_byte */
uint8_t story_card_text_byte(uint16_t at);
uint16_t story_card_text_word(uint16_t at);

/* ---- the map's collision tests (map/collision.c, tile_behaviour.c) ---- */

/* by a tile behaviour's low 3 bits (the tables at $80:BF0A, $BF12, $BF1A,
   $BF22): a wall actors are pushed out of, a floor they settle on, ground
   the player does not stand firm on, and the tile's kind (map.h) */
bool tile_is_wall(uint8_t low3);
bool tile_is_floor(uint8_t low3);
bool tile_is_soft(uint8_t low3);
uint8_t tile_kind(uint8_t low3);
/* the word `at` bytes into a probe list (Actor.probes): at a probe's
   offset its x offset, at + 2 its y offset */
uint16_t probe_word(DataRef list, uint16_t at);
/* byte i (0-4095) of the tile behaviour table of the map whose metatiles
   `metatiles` names (level_metatiles in data.h) */
uint8_t tile_behaviour_byte(DataRef metatiles, uint16_t i);

#endif
