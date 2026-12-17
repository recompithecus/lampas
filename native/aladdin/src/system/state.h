/*
 * state.h: the game's shared state, g (plan section 3, "Work RAM").
 *
 * Each field is one the original kept in work RAM and more than one area
 * reads, typed by what it holds. Its comment gives the original's address
 * (and, where the field holds a part of a byte or a value the original kept
 * scaled, how), so the state comparison (tools/state_fields.csv) can line it
 * up with a recording of the original. Fields are grouped by the area that
 * mostly writes them (counted in src/aladdin).
 *
 * Not here: work RAM whose purpose the record does not yet establish (the
 * V_xxxx names), sizes the record does not establish, and what only one
 * file uses. The session that converts the code reading such bytes names
 * them by what they do and adds them here, under its area, with a small
 * exact edit; a variable only one file uses stays static in that file. The
 * direct page's scratch ($000C up) and the task stacks are locals and
 * arguments, never fields.
 */
#ifndef ALADDIN_STATE_H
#define ALADDIN_STATE_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "data/data.h"
#include "data/video_tables.h"
#include "video/slot_gfx.h"
#include "video/video_art.h"
#include "actor/kind_own.h"

/* one cell of the text layer's map */
typedef struct TextCell {
    uint16_t tile;              /* the tile's number, 0-1023 */
    uint8_t palette;            /* 0-7 */
    uint8_t priority;           /* 1: in front of the other layers */
    uint8_t hflip, vflip;
} TextCell;

/* ---- records ---- */

/* A task (docs/aladdin/TASKS.md): one of 8 slots of $18 bytes from $006F.
   The original's saved S and stack top (+$02-$05) are gone: a task's place
   is its entry and its resume point (decision 1: every wait a state). */
typedef enum {
    TASK_FREE = 0x00, TASK_WAITING = 0x01, TASK_READY = 0x04, TASK_RUNNING = 0x08, TASK_NEW = 0x0C
} TaskState;

typedef struct Task {
    uint8_t state;              /* +$00 ($006F + $18 n): TaskState */
    uint8_t wait;               /* +$01: frames left to wait; the NMI's countdown makes it ready at 0 */
    uint8_t param;              /* +$06: the byte its creator gave it */
    uint16_t entry;             /* the task's entry, a TaskEntry of system/ (stage 4); the original's entry address */
    uint16_t resume;            /* where its chain stopped, in that entry's own numbering; 0 at its start */
    uint16_t calls[5];          /* where each waiting routine its entry called stopped, one to five calls down
                                   (system/task.h, task_enter); 0 not entered */
    union {
        uint8_t bytes[17];      /* +$07-$17: the task's own data; each entry's named view is stage 4's */
        struct {                /* slot 0 in the opening story (game/opening_story.c) */
            uint16_t frames_left;   /* $0076: frames the scene still runs */
            uint8_t unused_0078;
            uint16_t part3_done;    /* $0079: counted up by the story's third part at its end */
            uint16_t part2_done;    /* $007B: counted up by its second part */
        } story;
        struct {                /* slot 0 in the ending's story (game/story_scenes.c): $0076, $007C and $007D (the figures' shared
                                   bytes $0078-$007B are g.story_in_place, story_part3_done, story_part1, story_part2) */
            uint16_t frames_left;   /* $0076: frames the scene still runs */
            uint8_t end_sound;      /* $007C: nonzero, the parameter of sound command $F6 queued as the scene ends */
            uint8_t end_wait;       /* $007D: the frames waited after it */
        } ending_story;
        struct {                /* GenieScreen (game/genie_screen.c): its working bytes $A5-$AB and $B3-$B4, and the prize it ends with */
            uint8_t a5, a6, a7, a8; /* the lamp's speed is $A5-$A7 (24 bits) and $A8 its step; the wheel's speed is $A5-$A6, its
                                       angle accumulator $A7-$A8 (the angle is $A8) */
            uint8_t slot;           /* $A9: the zoom's phase 0-3; the wheel's slot count 0-7 */
            uint8_t zoom;           /* $AA: the zoom's value; on the wheel, nonzero once it has slowed into a slot */
            uint8_t reset_wait;     /* $AB: frames before the scale resets */
            uint8_t count_fraction; /* $1A1B: the lamp's count's fraction (its whole part is layer_offset_y) */
            uint8_t gems;           /* $B3: the prize still to give */
            uint8_t song;           /* $B4: the prize's song */
            uint8_t prize;          /* the prize the wheel stopped at (0-6) */
            uint8_t signal;         /* the figure's cue for it ($B5: 2, or $80 for a continue) */
        } genie;
        struct {                /* EndingStagesTask (game/ending.c), slot 0: $0076-$0082 */
            uint8_t stage;          /* $0076: the stage being played back (its index in the hold table) */
            uint8_t step;           /* $0077: the play-back's step (0 or 1): its scroll and wipe entries */
            uint32_t wipe_left;     /* $0078: the window's left edge, 16.8 pixels in bits 8-23 */
            uint32_t wipe_right;    /* $007C: its right edge */
            uint16_t frames;        /* $0080: frames of the stage played */
            uint8_t single;         /* $0082: the one stage played alone (fewer than 50 items) */
        } ending_stages;
        struct {                /* EndingTextTask and EndingStageTextTask (game/ending.c): TextBandsReveal's and Conceal's
                                   step comes first, as video/ keeps it */
            uint8_t step;           /* the band pair being set */
            uint8_t timed;          /* $00F4: 14, the timed pages' place in the page tables; 0 the untimed captions */
            uint8_t waits;          /* the long waits left after the last page */
            uint16_t timer;         /* $00EF: frames the page is shown */
        } ending_text;
        struct {                /* SceneSpinZoomTask (game/ending.c); its angle is the task's parameter */
            uint8_t speed;          /* +$07: the angle's step */
            int8_t zoom;            /* +$08 */
            uint8_t speed_count;    /* +$09: frames to the next speed-up */
            uint8_t zoom_count;     /* +$0A: frames to the next zoom step */
        } spin_zoom;
        struct {                /* slot 0 on the title (game/title_task.c) */
            uint8_t fade;           /* $0076: the colour fade's step, counted up to 0 */
        } title;
        struct {                /* the colour fades and the palette sequence (video/tasks.c): the register the
                                   original kept on the task's stack across its waits, so no address (native only) */
            int8_t step;            /* the fade's grey level, or the sequence's step */
        } video;
        struct {                /* the story's text task (game/story_text.c); its frames between characters
                                   are the slot's parameter, as the original's */
            uint8_t palette;        /* +$07: the text's palette, 0-7 */
            uint8_t column;         /* +$08 */
            uint8_t row;            /* +$09: each two of the text layer's rows */
            uint16_t origin;        /* +$0A: the text layer's byte offset of the first row and column */
            uint16_t at;            /* the next byte of the text (the original kept it on the task's stack) */
        } story_text;
        struct {                /* ShakeTask (video/shake.c): its record at $75-$78 of its slot, and the count the
                                   original kept in Y across its waits (native only) */
            uint8_t layer;          /* $0075 (slot 0's; +$06 of the slot): the layer, an offset from $1A1C */
            uint8_t sways;          /* +$07 */
            uint8_t frames;         /* +$08: frames a half-sway */
            uint8_t step;           /* +$09: pixels a frame */
            uint8_t left;           /* frames left of the half-sway (Y) */
        } shake;
        struct {                /* Bg1WobbleTask (video/shake.c) */
            int16_t step_x;         /* +$07 of the slot (word) */
            int16_t step_y;         /* +$09 (word) */
            uint8_t swing;          /* +$0B: frames a swing */
            uint8_t swing_left;     /* +$0C */
            uint8_t left;           /* +$0D: frames in all left */
        } wobble;
        struct {                /* PasswordScreen (game/password_screen.c): the original's $A5-$AD */
            uint8_t slot;           /* $A5: the slot being changed (0-3) */
            uint8_t picture[4];     /* $A6-$A9: each slot's picture (0-5) */
            uint8_t matched;        /* $AC: nonzero once the pictures were a password */
            uint8_t count;          /* $AD: frames of the message left */
        } password;
        struct {                /* ContinueScreenTask (game/continue_screen.c) */
            uint8_t wait_left;      /* $7E: frames the wait with no continues left still runs */
        } continue_screen;
        struct {                /* StoryCardTask (game/story_card.c): the original's direct page $4C-$54 */
            uint16_t list;          /* $4C: the list's current byte */
            uint16_t text_at;       /* $4E: the next character's byte offset in the text map */
            uint16_t text;          /* $50: the text's current byte */
            uint16_t count;         /* $52: frames left (a byte, or a word while typing) */
            uint8_t attr;           /* $54: the line's attribute byte */
        } story_card;
        struct {                /* WindowEffectTask's waves (video/window_effects.c) */
            uint16_t phase;         /* +$06 of the slot (word): the sine's start */
            uint8_t step;           /* +$08: lines a step of the sine lasts */
            uint8_t count;          /* +$09 */
        } waves;
        struct {                /* ColourBandTask (video/colour_bands.c) */
            uint8_t step;           /* +$06 of the slot: how far the lower bands are dimmed */
        } bands;
        struct {                /* window effect 6's opening (video/window_effects.c) */
            uint8_t unused_07;
            uint8_t lines;          /* +$08 of the slot: lines open */
            uint8_t half;           /* +$09: the half-height */
            uint16_t edge_row;      /* the line the edges are worked up from (the original kept its offset in X on the stack
                                       across its waits; native only) */
        } opening;
        struct {                /* TextBandsReveal and TextBandsConceal (video/text_bands.c) */
            uint8_t step;           /* $F7 of the task's page: the band pair being set */
        } text_bands;
        struct {                /* window effect 10 (video/window_effects.c) */
            uint8_t place;          /* its per-line effect's place (state.h's LineEffect), turned off as it closes */
            uint8_t lines;          /* the window's lines over 2: the spot's line on the screen, halved, rounded up */
        } spot;
        struct {                /* window effect 11 (video/window_effects.c) */
            uint8_t top;            /* the lines above the window */
            uint8_t middle;         /* the window's lines over 2 */
            uint8_t left;           /* its left edge (its right is the left's complement) */
        } narrow;
        struct {                /* IrisCloseTask (video/iris_close_task.c) */
            uint16_t x;             /* the iris's centre (the original kept them at $00BF and $00C1) */
            uint16_t y;
        } iris;
        struct {                /* TextBlinkTask (video/tasks.c) */
            uint8_t blinks;         /* $A5 of its direct page: blinks left */
            uint8_t layout;         /* the line's layout (the original kept it in X across its waits; native only) */
        } text_blink;
    } own;
} Task;

/* An actor's record (docs/aladdin/ACTORS.md, src/aladdin/include/actor.h,
   actor_anim.h): the player's at $08DB, then 35 of $50 bytes from $092B.
   Positions and speeds are 24 bits, a fraction byte and then a 16-bit
   whole part, kept here as one value 16.8 that wraps at 24 bits as the
   original's. The original's resume address (+$02-$05: P, the PC, the
   bank) is a resume point of the kind's code. */
typedef struct Actor {
    uint8_t state;              /* +$00: 0 free, 1 waiting, 8 running, $0C and up to start */
    uint8_t wait;               /* +$01: frames left to wait */
    uint16_t resume;            /* +$02-$05, as a resume point of its kind's code */
    uint8_t kind;               /* +$06: picks its hit box (the table at $C29A), its animation set, its KIND_COUNT entry */
    uint8_t spawn_byte;         /* +$07: the byte its spawner gave it */
    uint8_t anim_flags;         /* +$08: bit 3 animated; bits 0-1 the frame's parity, for some kinds */
    uint8_t flags;              /* +$09: bit 7 a routine of its kind runs each frame it waits; bit 6 it can be hit; bits 4-5 its sprite priority */
    uint32_t x;                 /* +$0B-$0D: 16.8, pixels */
    uint32_t y;                 /* +$0E-$10: 16.8, pixels */
    uint8_t view_box;           /* +$12: its box for ActorsInView, 8 bytes a box (0, 8, 16, 24, 32) */
    uint8_t facing;             /* +$14: 0 right (x grows), else left */
    uint8_t flip;               /* +$15: how it is drawn: bit 0 set, turned left (its sprites mirrored, a child's spawn point to its left); mostly equal to facing (1 left), though some code turns only facing */
    DataRef probes;             /* +$16-$17: its probe list (map/'s collision tests read it: map/map.h) */
    union {
        uint8_t probe_at;       /* +$18: the probe the next test uses, a byte offset in the list (4 a probe) */
        uint8_t list_done;      /* +$18, a piece of the chain (kinds $73-$75: chain_followers.c, kind_steps.c): counted up once it has finished (ActorListAllDone's test) */
    };
    union {
        int32_t speed_x;        /* +$19-$1B: 16.8, along the facing */
        int32_t start_x;        /* +$19-$1A, a course platform (kind $47, course_platform.c): its x pixels as the frame began */
        uint16_t way_back;      /* +$19-$1A, the block platform (kind $68, kind68.c): 0 on its way out, 1 on its way back (the low word alone) */
    };
    union {
        uint8_t accel_x;        /* +$1C: added to or taken from speed_x (fraction) */
        uint8_t last_direction; /* +$1C, a course platform: the direction its animation was last started by ($FF none) */
        uint8_t leg_blocks;     /* +$1C, the block platform: the block steps left of its leg */
    };
    union {
        int32_t speed_y;        /* +$1D-$1F: 16.8, down positive */
        int32_t start_y;        /* +$1D-$1E, a course platform: its y pixels as the frame began */
        uint16_t rider_x;       /* +$1D-$1E, the block platform: Aladdin's x pixels as its wait began (the low word alone) */
    };
    union {
        uint8_t accel_y;        /* +$20: gravity (fraction) */
        uint8_t course_speed;   /* +$20, a course platform: its speed along the course */
        uint8_t rider_pause;    /* +$20, the block platform: frames after Aladdin leaves it before it carries him again */
    };
    union {
        uint8_t spawn_at;       /* +$21: where it spawns a child, an index into the spawn offsets */
        uint8_t holds;          /* +$21, an actor that takes hold of Aladdin (ActorHoldPlayer): nonzero while it holds him */
        uint8_t drop_number;    /* +$21, a drop of FlagDropThree (kind $30): its number, 2 down to 0, which picks its fall */
    };
    uint16_t picture_gfx;       /* +$22: the frame's picture's place in g.actor_pictures (the original kept $2000 more: its work-RAM address) */
    uint16_t anim_table;        /* +$24: its set's animation table, in the animation data */
    uint8_t frame_time;         /* +$26: frames the frame has left */
    uint8_t picture;            /* +$27: the frame's picture; at a start, the animation's number */
    uint8_t redraw;             /* +$28: $FF when its picture changed */
    uint32_t look;              /* +$2B-$2C: sprite tile base and palette (actor_anim.h's ACTOR_2C is its high byte); bits 16 up the slot, when 5 or more (video/slot_gfx.h) */
    uint8_t anim;               /* +$2D: the animation's offset in its set's table (its number times 2) */
    uint8_t anim_high;          /* +$2E: AnimStart adds it as the high byte of anim's offset; kind $41 keeps its own byte here */
    uint8_t frame;              /* +$2F: the frame in the animation */
    uint8_t loop_back;          /* +$30: frames the animation steps back at its end */
    uint16_t gfx_base;          /* +$31: its set's graphics, in the picture list */
    uint8_t pool_number;        /* +$33: in the 28-record pool, its number (28 down to 1) */
    uint8_t placement;          /* +$34: the placement it came from (g.placed); $FF a child, which has none */
    struct Actor *next;         /* +$37-$38: the next record in its list; NULL ends it (0 in the original) */
    uint16_t tile_slot;         /* +$39: the animated-tile slot it holds (1-4, or past them in a larger view), 0 none */
    DataRef stream;             /* +$4A: where its byte stream goes on */
    int (*code)(struct Actor *a); /* native: the code that owns its resume point (actor.h's ActorCode): its kind's entry, or what ActorRunAs gave it */
    uint16_t call_at;           /* native: where a shared routine that waits inside it goes on (actor.h), 0 none;
                                   the original kept its caller's return at +$4E and its own place in +$02-$05 */
    uint8_t placed_here;        /* native: made by its placement (ActorPlace), not by another actor or a task (which leave +$34 0 or $FF) */
    uint8_t outside_play;       /* native: kept by a scene's clear in a view larger than the original's, as the clear would have removed it
                                   (ActorsClearForScene): drawn and running, not counted with its kind, touching and touched by nothing, freed
                                   once out of the view; what it makes is outside play too (1: not counted with its kind; 2, a second-pool record: counted) */
    uint8_t on_screen;          /* native: set by ActorsInView with the in-view flag (bit 6 of flags): the original's own 256 x 224 view box holds the
                                   range point, as that flag meant at the original's view; see ACTOR_ON_SCREEN */
    DataRef own_pictures;       /* +$29-$2A, for the kinds that send their own pictures: the list ActorPictureSend sends them
                                   from (the original's word in the data bank); those kinds' +$29 is this, the others' own (kind_own.h) */
    ActorOwn own;               /* +$0A, $11, $13, $16-$18, $29-$2A, $35-$36, $3A-$49, $4C-$4F, $4A-$4B: the bytes each kind keeps for itself, in record order, then the stream's two bytes, which a kind that keeps no stream uses for its own; each kind's view of them is in actor/kind_own.h */
} Actor;

_Static_assert(offsetof(Actor, own) == offsetof(Actor, own_pictures) + sizeof(DataRef),
               "own's views keep it where the plain 32 bytes were: right after own_pictures");

/* the own bytes by place (kind_own.h's order), for the developer tools alone */
static inline uint8_t *actor_own_raw(Actor *a) { return a->own.raw; }

#define DRAW_LIST_MAX 192       /* the most a draw list can hold: 32 at 256 x 224, 32 x the view's area up to this (draw_count is a byte) */
#define ACTOR_RECORDS 36        /* the player's and 35 more: $08DB to $141A */
#define ACTOR_POOL_SIZE 28      /* the records from $0B5B */
#define ACTOR_POOL_B_SIZE 5     /* the records from $09CB */

/* A queued change of a map tile ($071D, 8 bytes each), made by
   TileChangesApply: 32 fit before $0821; the original checks no bound. */
typedef struct TileChange {
    uint16_t x, y;              /* +$00, +$02: the point, pixels (bit 3 set: the tile's middle) */
    uint16_t tile;              /* +$04: the new map tile (an offset in the level's metatiles) */
} TileChange;

#define TILE_CHANGES_SIZE 32

#define LEVEL_TILES_WORDS 0x8000    /* the original's bank $7F, a word a tile, as far as a screen's offset reaches */
#define SCREEN_MAP_PLACES 1024      /* 32 x 32 */
#define BLOCK_SOURCES_SIZE 40       /* the most screens a level builds (40, from the map headers) */
/* One of a scroll layer's four edges (+$00 left, +$0A right, +$14 top,
   +$1E bottom of its record, 10 bytes each): a cell of its video map (64 x 32
   cells, two screens across) and the same place in the level's map. */
typedef struct ScrollEdge {
    uint8_t column;             /* its video map cell: column 0-63 (32 up: the second screen) */
    uint8_t row;                /* row 0-31 */
    uint16_t map;               /* +$02: its screen's place in the screen map (g.block_map), a byte offset: 2 across, $40 down */
    uint16_t block;             /* +$04: its metatile in the screen, a byte offset: 2 across, $20 down */
    uint16_t half;              /* +$08: its tile in the metatile: 2 the right half, 4 the bottom */
} ScrollEdge;

/* A scroll layer's record ($156 bytes: the play field's at $1738, the
   backdrop's at $188E). Offsets in the record. +$3D, +$41 and +$47-$49
   are read by nothing. */
typedef struct ScrollLayer {
    ScrollEdge edge[4];         /* +$00: left, right, top, bottom */
    uint16_t column_length;     /* +$28: tiles a column draws */
    uint16_t row_length;        /* +$2A: tiles a row draws */
    uint16_t drawn_x;           /* +$34: the x its drawn tiles reach to */
    uint16_t drawn_y;           /* +$36: the y its drawn tiles reach to */
    uint8_t column_side;        /* +$38: the side of the column being drawn: 0 right, 1 left */
    uint8_t row_side;           /* +$39: the side of the row being drawn: 0 down, 1 up */
    uint32_t scroll_x;          /* +$3A-$3C: 16.8, pixels */
    uint32_t scroll_y;          /* +$3E-$40: 16.8, pixels */
    uint16_t map_base;          /* +$42: the layer's block map in the level map, a word offset */
    uint16_t block;             /* +$44-$45: a screen's metatile list, its offset in the level tiles (+$46, its bank: always the original's $7F) */
    uint16_t metatile;          /* +$4A-$4B: a metatile's four tiles, its address in the level's metatiles' bank */
    DataRef metatiles;          /* +$4C: the level's metatiles' bank (LayerSetup: the bank LevelMapBuild left at $005C) */
    uint8_t edges;              /* +$4F: the edges it draws: 1 right, 2 left, 4 bottom, 8 top */
    uint8_t column_parts;       /* +$50: a drawn column to copy: 1, or 2 past 32 tiles */
    uint8_t column_at;          /* its video map column (its top: row 0) */
    uint16_t column[32];        /* +$53: its tiles, a ring from its row */
    uint8_t row_parts;          /* +$D3: a drawn row to copy: 2, the two screens */
    uint8_t row_at;             /* its video map row (its start: column 0, both screens) */
    uint16_t row[64];           /* +$D6: its tiles, a ring from its column */
} ScrollLayer;

/* A palette cycle's record ($15F1 + 14 n; its running byte, +$00, is
   g.palette_cycle_running[n]): a script of colour frames played into the
   palette, round and round. */
typedef struct PaletteCycle {
    uint8_t cycle;              /* +$01: its number, in the cycle table */
    uint8_t frames;             /* +$02: the frames in its script */
    uint8_t colours;            /* +$03: the colours in a frame */
    uint8_t wait;               /* +$05: frames before the next frame */
    uint16_t first;             /* +$06: the script's first frame, an offset in the frames' data */
    uint16_t next;              /* +$08: the next frame, the same */
    uint16_t at;                /* +$0A: the first colour it sets, a byte offset in the palette */
    uint8_t step;               /* +$0C: 0 find its script, 1 restart, 2 a frame, 3 wait */
    uint8_t left;               /* +$0D: frames left before a restart */
} PaletteCycle;

/* A column or row queued to draw ($1A48, $1A68: rings of 8 of 4 bytes). */
typedef struct LayerEdge {
    uint8_t layer;              /* +$00: the layer's record, as 0 (play field) or 1 (backdrop) */
    uint8_t side;               /* +$02: 0 right or down, 1 left or up */
} LayerEdge;

/* a piece of unpacked graphics that is loaded (video/unpack.c): which, and the places the cartridge's copy and upload
   tables name its bytes by */
typedef enum { GRAPHICS_SET, GRAPHICS_ANIM_SET, GRAPHICS_LEVEL_TILES, GRAPHICS_LEVEL_KEPT } GraphicsKind;
#define GRAPHICS_LOADED 128
typedef struct LoadedGraphics {
    uint16_t place, length;     /* the tables' places it covers */
    uint16_t skip;              /* the piece's byte at `place` */
    uint16_t id;                /* the set, animation set or level */
    uint8_t what;               /* GraphicsKind */
    uint8_t part;               /* GRAPHICS_LEVEL_TILES: which part */
} LoadedGraphics;

/* The maps and tile sets a layer can show (VideoMap, VideoTiles) are video/video_art.h's. */

/* A value sequence ($1645 + 16 n, ten; level/sequences.c): a list of
   words, each held for some frames. Its new-word byte (+$04) and its word
   (+$08), the VRAM list it names, are video's g.vram_list_pending[n] and
   g.vram_list[n], which the NMI's upload reads and clears. */
#define SEQUENCES 10
typedef struct Sequence {
    uint8_t running;            /* +$00: nonzero while it runs */
    uint8_t number;             /* +$01: its list in the sequences' table (an offset, 3 bytes an entry) */
    uint8_t length;             /* +$02: its list's length in bytes */
    uint8_t index;              /* +$03: its entry's offset in the list */
    uint8_t wait;               /* +$05: frames left of the word */
    DataRef list;               /* +$06: its list */
    uint8_t started;            /* +$0C: nonzero once started */
} Sequence;

/* The per-line effects (video/lines.c): an effect gives some of the picture's settings a value line by line. Each
   is set up in one of seven places, numbered 1-7 as the original's (whose $03B6 holds a bit for each place shown),
   and the picture applies those shown in their places' order: where two set the same thing on a line, the later
   place's shows. The levels' own tables take places 1-3 (level 6's drifting backdrop bands 2), the backdrop's bands
   4, the ending's text bands 5, the colour bands 7, and a window effect the highest of 4-7 not shown
   (video/window_effects.c). */
typedef enum {
    LINES_NONE,
    LINES_LEVEL6_LAYERS,        /* level 6's main-screen layers, from its table (data/video_tables.c) */
    LINES_LEVEL11_MODE,         /* level $11's modes, from its table */
    LINES_LEVEL11_BG3_Y,        /* level $11's BG3 y, from its table */
    LINES_LEVEL11_LAYERS,       /* level $11's main-screen layers, from its table */
    LINES_BACKDROP_BANDS,       /* the backdrop's x by bands (video/parallax.c): g.backdrop_band_x */
    LINES_TEXT_BANDS,           /* the ending's text bands (video/text_bands.c): g.text_band_use */
    LINES_COLOUR_BANDS,         /* level 6's colour bands (video/colour_bands.c): g.colour_bands */
    LINES_CIRCLE_WINDOW,        /* window effect 2: window 1 the circle's (video/circle_wipe.c): g.circle_window */
    LINES_WAVES_WINDOW,         /* window effects 3 and 6: window 1 the waves' (video/window_effects.c): g.waves_window */
    LINES_MODE_BAND,            /* window effects 4 and 7: a band of Mode 7: g.mode_band */
    LINES_BOXES_WINDOW,         /* window effect 8: window 1 round two places of the level: g.boxes_window */
    LINES_LOWER_SPRITES,        /* window effect 9: the sprites on the sub screen above a line of the level: g.lower_sprites */
    LINES_SPOT_WINDOW,          /* window effect 10: window 2 round a spot of the level: g.spot_window */
    LINES_NARROW_WINDOW,        /* window effect 11: window 2 narrowing: g.narrow_window */
    LINES_SPRITE_BAND           /* window effect 12: the sprites on the main screen in a band: g.sprite_band */
} LineEffect;

#define LINE_PLACES 8           /* places 1-7 (0 is not one) */

/* g.line_effects_on: each place's bit, its effect shown */
#define LINES_ON(place) (1u << (place))
enum {
    LINES_ON_LEVEL_1 = LINES_ON(1),     /* place 1: level 6's layers, level $11's modes */
    LINES_ON_LEVEL_2 = LINES_ON(2),     /* 2: level 6's drifting backdrop bands, level $11's BG3 y */
    LINES_ON_LEVEL_3 = LINES_ON(3),     /* 3: level $11's main-screen layers */
    LINES_ON_BACKDROP = LINES_ON(4),    /* 4: the backdrop's bands, or a window effect */
    LINES_ON_TEXT_BANDS = LINES_ON(5),  /* 5: the ending's text bands, or a window effect */
    LINES_ON_WINDOW = LINES_ON(6),      /* 6: a window effect */
    LINES_ON_COLOUR_BANDS = LINES_ON(7) /* 7: level 6's colour bands, or a window effect */
};

/* a window's edges line by line, in the original's columns (a left edge past the right: no window on the line) */
typedef struct LinesWindow {
    uint8_t left[PICTURE_LINES];
    uint8_t right[PICTURE_LINES];
} LinesWindow;

/* the layers a screen shows line by line: the engine's per-line fields, 1 shown and 0 not */
typedef struct LinesLayers {
    int32_t bg[4][PICTURE_LINES];
    int32_t sprites[PICTURE_LINES];
} LinesLayers;

/* the picture's mode line by line and what comes with it: the engine's per-line fields */
typedef struct LinesMode {
    int32_t mode[PICTURE_LINES];
    int32_t bg3_priority[PICTURE_LINES];
    int32_t tile_size[4][PICTURE_LINES];    /* BG1-4's: 8 or 16 */
    uint8_t modes;              /* a bit per mode some line is in */
    uint8_t other_mode;         /* the first line's mode that is not Mode 7 (the tiles' depth on a Mode 7 screen); $FF none */
} LinesMode;

/* the fixed colour line by line: each channel's level, or -1 where the lines take the frame's (g.fixed_red ...) */
typedef struct LinesColour {
    int8_t red[PICTURE_LINES];
    int8_t green[PICTURE_LINES];
    int8_t blue[PICTURE_LINES];
} LinesColour;

#define DRIFT_BANDS 11          /* level 6's drifting backdrop bands (data/level_tables.h's BANDS) */

/* A sound request the game queued (audio/sound.h): an effect below $F0, else the driver's own; a fade's speed */
typedef struct SoundRequest {
    uint8_t command;
    uint8_t speed;
} SoundRequest;

#define SOUND_REQUESTS 16

/* ---- the state ---- */

typedef struct GameState {
    /* -- system -- */
    uint8_t frame_count;        /* $032E: counts NMIs (8-bit) */
    uint16_t random;            /* $032B: stepped by RandomNext */
    Task tasks[8];              /* $006F */
    uint8_t task_current;       /* $0327: the running task's slot (the original: its byte offset, $18 a slot) */
    uint8_t task_slots;         /* $0328: how many slots the scheduler scans */
    uint8_t kept_options[3];    /* $0003: the options screen's settings, kept across a reset */
    uint8_t kept_options_sum;   /* $0006: their 8-bit sum */
    uint16_t pad_held[2];       /* $0377, every 2 bytes: each pad's buttons held, as the SNES's word (B bit 15 ... R bit 4) */
    uint16_t pad_pressed[2];    /* $037B, every 2 bytes: each pad's buttons newly pressed this frame */
    uint16_t pad1_held;         /* $037F: pad 1's held buttons as the actions were read from them */
    uint16_t pad1_pressed;      /* $0381: pad 1's newly pressed buttons, the same */
    uint16_t control_masks[4];  /* $0348: per action, the buttons the options give it */
    uint8_t action_held[4];     /* $0383: per action, 1 while one of its buttons is held */
    uint8_t action_pressed[4];  /* $0387: per action, 1 when one of its buttons was just pressed */
    uint8_t play_mode;          /* $0331: 0 the pads; 2 a demo, the pad read from its script (1, the recorder, never on retail) */
    uint16_t demo_input_at;     /* $033B: the demo's next pad entry, a byte offset into its script */
    uint16_t demo_buttons;      /* $033D: the demo's buttons for pad 1 (its script's directions, Start, Select, Y and B) */
    uint8_t demo_input_frames;  /* $033E: frames left on that entry */
    uint8_t demo_number;        /* $033F: the demo being played; also the stage per-stage tables are indexed by (wram.h's V_033F) */

    /* -- audio: the game's sound requests -- */
    uint8_t sound_request_read;     /* the next request to send (the original's queue at $03BB-$03DE held them as bytes) */
    uint8_t sound_request_write;    /* where the next request goes */
    SoundRequest sound_requests[SOUND_REQUESTS];    /* a ring; a fade's speed is in its request */
    uint8_t sound_special;      /* $03F8: the last special command queued ($F0, $F2, $F5, $F6) */

    /* -- video: the picture draw reads (the NMI's shadows, by meaning) -- */
    uint8_t brightness;         /* $03B8 bits 0-3 */
    uint8_t blank;              /* $03B8 bit 7 */
    uint8_t frame_work_on;      /* $03B7 bit 7: the per-frame work runs (task countdown, frame count, sound send, the picture sent); off while a screen is set up */
    uint8_t split_on;           /* $03B7 bits 4-5 nonzero: the screen turns on at the IRQ's line */
    uint8_t line_effects_on;    /* $03B6: a bit per place (1-7) whose per-line effect is shown (LINES_ON_*) */
    uint8_t main_layers;        /* $0399: bits 0-3 BG1-BG4, bit 4 sprites, on the main screen */
    uint8_t sub_layers;         /* $039A: on the sub screen */
    uint8_t window_main;        /* $038B: the layers the windows mask on the main screen */
    uint8_t window_sub;         /* $038C: on the sub screen */
    uint8_t mode;               /* $039D bits 0-2: the picture mode */
    uint8_t bg3_priority;       /* $039D bit 3 */
    uint8_t tile_size_16;       /* $039D bits 4-7: BG1-BG4 with 16 x 16 tiles */
    uint8_t window_edges[4];    /* $03A6-$03A9: window 1 left, right, window 2 left, right */
    uint8_t window_use[6];      /* $03AA, a nibble each: per BG1-4, sprites, colour: bit 0 window 1 inverted, 1 on, 2 window 2 inverted, 3 on */
    uint8_t window_logic[6];    /* $03AD, 2 bits each: per BG1-4, sprites, colour: 0 or, 1 and, 2 xor, 3 xnor */
    uint8_t blend_prevent;      /* $03AF bits 4-5 */
    uint8_t blend_clip;         /* $03AF bits 6-7 */
    uint8_t blend_use_sub;      /* $03AF bit 1: the sub screen, else the fixed colour */
    uint8_t blend_direct_colour;/* $03AF bit 0 */
    uint8_t blend_layers;       /* $03B0 bits 0-5: BG1-4, sprites, backdrop */
    uint8_t blend_half;         /* $03B0 bit 6 */
    uint8_t blend_subtract;     /* $03B0 bit 7 */
    uint8_t fixed_red;          /* $03B2 bits 0-4 */
    uint8_t fixed_green;        /* $03B3 bits 0-4 */
    uint8_t fixed_blue;         /* $03B4 bits 0-4 */
    uint8_t mosaic_size;        /* $03B1 bits 4-7 */
    uint8_t mosaic_layers;      /* $03B1 bits 0-3 */
    uint8_t text_bands[16];     /* $1C8E: the text bands' window bytes (video/text_bands.c) */

    /* -- video: the per-line effects (LineEffect; video/lines.c draws them) -- */
    uint8_t line_effect[LINE_PLACES]; /* the effect set up in each place (LineEffect), shown by g.line_effects_on */
    uint32_t line_effects_made; /* a bit per LineEffect whose lines are made (as it starts, or at its first frame);
                                   GameRamClear clears it as the original cleared the RAM its tables were in, and an
                                   effect whose lines are not made sets nothing. The levels' and the text bands'
                                   tables are the cartridge's: always made */
    int32_t text_band_use[2][PICTURE_LINES]; /* the text bands as last committed: BG3's and BG4's window use on each
                                   line, the engine's bits (the frame's logic added as drawn) */
    LinesColour colour_bands;   /* level 6's colour bands (video/colour_bands.c) */
    LinesWindow circle_window;  /* the circle wipe's window (video/circle_wipe.c) */
    LinesWindow waves_window;   /* window effects 3 and 6's: the window the waves move (video/window_effects.c) */
    LinesWindow boxes_window;   /* window effect 8's */
    LinesWindow spot_window;    /* window effect 10's (made while its spot is on the screen) */
    LinesWindow narrow_window;  /* window effect 11's */
    int32_t lower_sprites[PICTURE_LINES]; /* window effect 9's: the sprites on the sub screen (1) or not (0) */
    LinesMode mode_band;        /* window effects 4 and 7's */
    LinesLayers sprite_band;    /* window effect 12's: the main screen's layers */
    uint32_t bg_x[3];           /* $19EC, every 8 bytes: BG1-3's x, 24.8: the pixels the middle two bytes */
    uint32_t bg_y[3];           /* $19F0, every 8 bytes: BG1-3's y, 24.8, as bg_x */
    VideoMap bg_map[3];         /* $03A0-$03A2: BG1-3's map (its size comes with it) */
    VideoTiles bg_tiles[4];     /* $03A4-$03A5, a nibble each: BG1-4's tiles (at $5000 the 2bpp or 4bpp set by the mode they draw in) */
    int16_t m7_matrix[4];       /* $038D, $038F, $0391, $0393: Mode 7's a, b, c, d, 8.8 */
    uint16_t m7_centre_x;       /* $0395 */
    uint16_t m7_centre_y;       /* $0397 */
    uint16_t scroll_x_min;      /* $1A40: the play field's scroll x at its least */
    uint16_t scroll_x_max;      /* $1A42: and at its most */
    uint8_t scroll_kind;        /* $083D: the level's scroll handler (ScrollUpdate), times 2 */
    uint8_t camera_window_step; /* $1A09: added to camera_window for the window the camera uses */
    uint16_t camera_aim_x;      /* $03F1: added to the scroll x for the point the camera keeps the player from */
    uint16_t camera_push;       /* $1A0A: how the camera moved across this frame: 0 not, 1 right, 2 left */
    uint16_t scroll_x_held;     /* $1A10: nonzero, no following and no stop at empty blocks across */
    uint16_t scroll_y_held;     /* $1A12: the same up and down */
    int8_t camera_window;       /* $1A08: with $1A09, the camera's window in the scroll's table; negative, the
                                   camera does not follow the player */
    uint8_t screen_signal;      /* $146B: a byte the screens' code signals with; on the title, bit 7 set when the
                                   Mode 7 zoom (Mode7ZoomInTask) has ended; in play, the escort's and guards' marks */
    uint8_t split_line;         /* $1C7D: the IRQ's line; 0: line 8 */
    uint8_t mode7_how;          /* $0829: 0 the matrix not sent, 1 each element scaled first, 2 as it is */
    uint8_t mode7_scale[4];     /* $0825-$0828: a's, b's, c's and d's scale, 256ths (negated as the original's multiplier took it) */
    uint8_t frame_ready;        /* $0857: nonzero, the frame's sprites and layer edges go to the picture */
    uint8_t uploads_held;       /* $0403: nonzero, the value sequences' tiles wait (cleared at each frame's end) */
    LoadedGraphics loaded_graphics[GRAPHICS_LOADED]; /* the unpacked graphics that are loaded (video/unpack.c) */
    uint8_t loaded_graphics_count;
    uint8_t sprites_take_bg2_shift; /* $1A16: 8, the sprites move with BG2's shifts ($1A20, $1A24); 0 BG1's */
    uint16_t unpack_next;       /* $006B: the tables' place the next actor set's graphics are loaded at */
    uint16_t bg1_x_shift;       /* $1A18: added to BG1's x as it goes to the picture */
    uint16_t layer_offset_y;    /* $1A1C: added to BG1's y */
    uint16_t bg2_x_shift;       /* $1A20 */
    uint16_t bg2_y_shift;       /* $1A24 */
    uint8_t bg2_x_held;         /* $083C: nonzero, BG2's x is not sent */
    uint8_t bg1_held;           /* $1A14: nonzero, BG1's position is not taken from the play field */
    uint8_t bg2_follows;        /* $1A15: 0 the backdrop layer; $40 its y only; $80 the play field's x; else neither */
    uint16_t backdrop_offset_y; /* $1A2B: the backdrop's y less the play field's, 8.8 */
    uint16_t palette[PALETTE_ENTRIES]; /* $7E:FD00: the colours, 15-bit; past 256 the sprite palettes of the slots past the original's four */
    uint8_t palette_upload;     /* $0844: nonzero, the palette goes to the picture */
    uint16_t palette_saved[PALETTE_ENTRIES];/* $0406: colours kept to fade from */
    uint16_t palette_saved_at;  /* $0606: the first colour kept, a byte offset */
    TextCell text_map[32 * 32]; /* $7E:D800: the text layer's map, a cell each, row by row */
    uint8_t text_map_upload;    /* $0835: nonzero, the text map goes to its object */
    uint16_t text_upload_bytes; /* $03E1: how much of it goes, in bytes from its start */
    uint8_t text_parts_pending[3]; /* $0836: nonzero, that part of the text map goes */
    uint16_t sprite_count;      /* replaces the sprite table's free count and cursors ($084D, $0852, $0854); the table ($7E:FA80, $7E:FC80) is video/oam.c's list */
    uint8_t vram_list_pending[10]; /* $1649 + $10 n: the value sequence's new-word byte ($04 of its record at $1645 + $10 n): nonzero, upload its list */
    DataRef vram_list[10];      /* $164D + $10 n: its word ($08), the list of uploads (bank $80) */
    ScrollLayer layers[2];      /* $1738 the play field, $188E the backdrop */
    LayerEdge column_queue[8];  /* $1A48 */
    LayerEdge row_queue[8];     /* $1A68 */
    uint16_t column_queue_head; /* $1A88 */
    uint16_t column_queue_tail; /* $1A8A */
    uint16_t row_queue_head;    /* $1A8C */
    uint16_t row_queue_tail;    /* $1A8E */
    uint8_t fill_layers_left;   /* $1A90: while a level's maps fill */
    uint8_t fill_columns_left;  /* $1A91 */
    uint16_t scroll_x_before;   /* $19E5: the play field's scroll before this frame's move */
    uint16_t scroll_y_before;   /* $19E9 */
    uint16_t camera_stopped_x;  /* $1A0C: nonzero, an empty block stopped the scroll across */
    uint16_t camera_stopped_y;  /* $1A0E */
    uint32_t band_drift;        /* $1A2F-$1A31: 24 bits from its fraction byte */
    uint8_t palette_cycle_running[6]; /* $15F1 + 14 n: nonzero while palette cycle record n runs (its other
                                         bytes are video/'s to add) */
    PaletteCycle palette_cycle[6]; /* $15F1 + 14 n: the rest of palette cycle record n (video/palette_cycles.c) */

    /* -- video: the parallax (video/parallax.c) -- */
    uint16_t backdrop_stage;    /* $0841: PlayField3Stages's stage, times 2 */
    uint16_t backdrop_offset_y_high; /* $1A2D-$1A2E: backdrop_offset_y's high word (BackdropFollowOffsetY adds 4 bytes) */
    uint16_t backdrop_band_x[PICTURE_LINES]; /* the backdrop's x on each line, by its bands (BandTable's or
                                   ParallaxDrift's): the per-line effect LINES_BACKDROP_BANDS */
    uint32_t band_position[DRIFT_BANDS]; /* $7E:F800 + 4 n: their positions, 16.8 from the fraction byte, a byte past */
    uint16_t band_speed[DRIFT_BANDS]; /* $7E:F900 + 4 n: their speeds, in 256ths, added each frame (BandsSpeedUpTask's) */

    /* -- level and map -- */
    uint16_t level;             /* $035E: the level being played */
    uint16_t scroll_limit_x;    /* $1A04 */
    uint16_t scroll_limit_y;    /* $1A06 */
    uint8_t level_spot_count;   /* $0821: the level's trigger spots */
    DataRef level_spots;        /* $0822: their list */
    uint8_t tile_behaviour[4096]; /* $7E:C800: per map tile, how it behaves */
    uint16_t map_level;         /* the level LevelMapBuild last built: the banks it noted for its block lists,
                                   block tiles and metatiles ($0056, $0059, $005C, and the pointer $005A-$005C
                                   at $8000 of the metatiles) are that level's (g.level changes after) */
    uint16_t level_tiles[LEVEL_TILES_WORDS]; /* $7F:0000: the level's map, a map word a 16 x 16 tile, each screen
                                   16 x 16 tiles ($200 bytes) one after another as LevelMapBuild built them.
                                   Read at the byte offsets the screen map gives (up to $FFFF); past the screens
                                   built the original reads whatever else its bank $7F holds there (the graphics
                                   buffer from $5800, the screen map from $F000), which this array does not */
    union {                     /* $7F:F000-$F7FF: two uses of the same bytes in the original */
        uint16_t places[SCREEN_MAP_PLACES]; /* the screen map: 32 x 32 places, row by row; a place's high byte the
                                   byte offset of its screen's tiles in level_tiles over 256, its low byte 0 */
        uint8_t anim_set_of_kind[256];      /* $7F:F000 + kind: each kind's animation set (AnimSetsLoad, $FF none);
                                   LevelMapBuild clears these bytes and lays the screen map over them */
    } screen_map;
    uint16_t block_sources[BLOCK_SOURCES_SIZE]; /* $1BF5: per screen built, its block list (screen number * $80) */
    uint16_t block_sources_end; /* $0016 while a level's map is built: the entries listed (the original: their
                                   byte offset); LevelMapBuild empties the list */
    uint16_t tile_changes_count;    /* $0719: tile changes queued */
    uint16_t tile_changes_end;  /* $071B: the next record to fill (the original: its byte offset, 8 a record) */
    TileChange tile_changes[TILE_CHANGES_SIZE]; /* $071D */
    Sequence sequences[SEQUENCES]; /* $1645 + 16 n: the value sequences (their +$04 and +$08 are video's
                                      vram_list_pending[n] and vram_list[n]) */

    /* -- player -- */
    uint16_t player_top_speed;  /* $141D: 8.8 */
    int16_t player_run_accel;   /* $1440 */
    int16_t player_run_decel;   /* $1442: negative */
    int16_t player_turn_decel;  /* $1444: negative */
    uint8_t player_move;        /* $1420: standing, running, jumping ...: picks its animation */
    uint8_t player_dash;        /* $1459: 1 while the dash is held */
    uint16_t player_slowed;     /* $1457: frames the speed was held up to its least (counted as a word, read as its low byte) */
    uint16_t player_saved_x;    /* $145D: a position kept for the player, pixels */
    uint16_t player_saved_y;    /* $145F */
    uint8_t kind66_touched;     /* $1435: set while Aladdin touches a kind $66 (its wait routine); the player's frame work clears it */
    uint16_t player_ground_y;   /* $1455: where it last stood, pixels */
    uint16_t player_no_actor_landing; /* $1427: nonzero, Aladdin lands on no actor (ScrollUpdate's kind 2 reads its low 4 bits) */
    uint8_t player_box_wanted;  /* $1448 */
    uint8_t player_box;         /* $1449 */
    uint16_t test_box_x;        /* $1484: the box actors are tested against (the player's, PlayerBoxSet): its centre */
    uint16_t test_box_y;        /* $1486 */
    uint16_t test_box_half_w;   /* $1488 */
    uint16_t test_box_half_h;   /* $148A */
    uint8_t player_hurt_count;  /* $141B: counted up as he enters state $8C (hurt), 0 as the knockback ends; nonzero, he cannot land or be hit, and no level exit */
    uint8_t player_in_air;      /* $141C: counted up as he leaves the ground (jumps, falls), 0 as he lands or walks, and while an actor holds him; zero, he cannot land on an actor; nonzero, no level exit */
    uint8_t player_no_landing;  /* $145A: nonzero, frames with no hold on a ledge; bit 7, no landing on an actor */
    uint8_t player_landed;      /* $144E: 1 once he has landed on an actor */
    uint8_t player_on_actor;    /* $1428: counted up each frame a solid actor bears him (ActorSolidForPlayer); nonzero, no other tests him */
    uint8_t player_hurt_time;   /* $03F5: frames before it can be hit again */
    uint8_t view_edge_rule;     /* $145B: what the view's sides do to him (level/view_edges.c: 0-4) */
    uint8_t health;             /* $0367 */
    uint8_t player_move_was;    /* $141F: the move whose animation his frame work last started */
    uint8_t player_skid_started;/* $1422: nonzero once the skid's sound and pose have started */
    uint8_t player_fallen_out;  /* $1424: nonzero, he fell out of the map (PlayerEnter8CFrom1) */
    uint8_t player_ground_pushed; /* $1429: 2 on ground that pushes him, 1 on ground he slides on, else 0 */
    uint8_t player_stand_held;  /* $142B: nonzero, standing, he neither turns nor walks */
    uint8_t player_anim_held;   /* $142D: nonzero, his frame work does not step his animation */
    uint8_t player_hurt_frames; /* $142F: frames the knockback lasts while he has health */
    uint8_t player_scene;       /* $1430: nonzero, a scene moves him (bit 6: his animation held; bit 7: held while $081E is 0) */
    uint8_t player_actor_ground;/* $1434: while he stands on an actor, the ground's direction bits it gives (in place of the map's) */
    uint8_t player_touched_66;  /* $1435: set while he touches a kind $66; his frame work clears it */
    uint8_t player_no_crouch_jump; /* $1446: nonzero, no jump from a crouch */
    uint8_t player_air_throw;   /* $144B: frames left of a throw in the air */
    uint8_t player_air_frames;  /* $1451: frames in the air, counted up to $80 */
    uint8_t player_bounce_frames; /* $144F: frames left of a part of his bounce off an actor */
    uint8_t player_bounce_row;  /* $1450: the bounce's row of rising speeds (0 the lowest) */
    uint8_t player_let_go;      /* $1458: nonzero, what holds him lets him go */
    int16_t test_box_offset_x;  /* $148C: its centre from his place */
    int16_t test_box_offset_y;  /* $148E */

    /* -- game: progress -- */
    uint8_t health_marks;       /* $0365: the most health */
    uint8_t continues;          /* $035B: continues left */
    uint8_t continue_yes;       /* $0076: nonzero once Aladdin has stepped into the continue screen's Continue (kind $26) */
    uint8_t continue_no;        /* $0077: and into its End */
    uint8_t cheat_start;        /* $0009: nonzero, play starts with 10 health marks (the title acts on it too) */
    uint8_t pause_block;        /* $0404: nonzero, no pause, and the actor loop runs only actors[1..7] past the player */
    uint8_t paused;             /* $0405: counted up while the game is paused */
    uint8_t play_starts;        /* $03FA: counted up each time a level's play is set up */
    uint8_t play_wait;          /* $03FB: nonzero, the frames each turn of the play loop waits (else 1): 8 from the point the chain scene's jump starts (PlayerSceneCued) */
    uint8_t layer_setup_mode;   /* $083F: the level's layer set-up mode */
    uint32_t frame_start_x;     /* $143A-$143C: the player's x as the frame began, 16.8 */
    uint32_t frame_start_y;     /* $143D-$143F: its y */
    uint8_t play_frames;        /* $147C: frames of the play time's second, 0-59 */
    uint8_t play_seconds;       /* $147D: counted up each second, unbounded */
    uint8_t play_digits[6];     /* $147E: the play time's digits, seconds' units up to the hours' tens */
    uint8_t game_begun;         /* $036F: nonzero once a game has begun */
    uint8_t level_restart;      /* $0360: the restart point the level starts at (0 or 1) */
    uint16_t play_countdown;    /* $0343: a countdown the title and the play loop step down each frame */
    uint8_t demo_was_last;      /* $0345: nonzero, the title's last idle show was the demo, so the next is the story */
    uint8_t player_flags;       /* $0347: bit 0 no hurt from the ground; bit 1 set in state $8C; bit 7 a ride */
    uint8_t level_marks_taken;  /* $0358: a bit per level whose health mark was taken */
    uint8_t level_flags;        /* $0359: eight flags the level's actors set */
    uint8_t level_switch_flags[8]; /* $7E:F260: eight level flags kind $3B's switches toggle and its markers show (bit 7:
                                   an actor marked it) */
    uint8_t opened_flags;       /* $035A: flags of things already opened */
    uint8_t progress_sequence;  /* $035C: the progress sequence (an offset in the progress table) */
    uint8_t progress_stage;     /* $035D: the stage in it */
    uint8_t lives_start;        /* $0362: the lives a level's play starts with */
    uint8_t lives;              /* $0364: lives left (the status line shows it, less 1) */
    uint8_t health_shown;       /* $0366: the health the status line's marks show (video/hud.c) */
    uint8_t lives_shown;        /* $0363: the lives as the status line shows them */
    uint8_t apples_shown;       /* $0368 */
    uint8_t hud_count_2_shown;  /* $036A */
    uint8_t hover_shown;        /* $036D */
    uint8_t apples;             /* $0369: apples left, two decimal digits */
    uint8_t hud_count_2;        /* $036B: the status line's second counter */
    uint8_t figures_touched;    /* $036C: counted up as kind $27's figures are touched */
    uint8_t hover_on;           /* $036E: nonzero, the fourth action makes him hover */
    uint16_t gem_sets_found;    /* $0373: a bit per set gem found */
    uint8_t gem_sets;           /* $0375: set gems found */
    uint8_t gem_sets_total;     /* $0376: gem_sets added up at each level end */
    uint8_t continue_frames;    /* $142E: counted up while the continue screen shows */
    uint8_t menu_blink_hidden;  /* $0847: nonzero, the menu's chosen line is blanked */
    uint8_t menu_blink_frames;  /* $0848: frames the line has been shown, or frames left blanked */
    uint8_t menu_choice;        /* $0849: the title menu's choice (0 start, 1 password, 2 options) */
    uint8_t menu_choice_was;    /* $084A: the choice the mark was drawn at */
    uint8_t menu_cursor_moves;  /* $084B: counted up at each move of the cursor */
    uint8_t genie_pick;         /* $00AC: the Genie's screen: a pick its kind $9E figures pose for (negative: a pose by
                                   genie_pose when $FF); they clear it once taken a pose */
    uint8_t genie_pick_one;     /* $00AD on the Genie's screen: nonzero, a pick's animation is 1 */
    uint8_t genie_pose;         /* $00AF: with genie_pick $FF: zero, pose 7; else 9 */
    uint8_t screen_cue;   /* $00AE: the scene's cue (kinds $A4, $A8): nonzero, its figures show */
    uint8_t story_in_place;     /* $0078: counted up by kind $9B's part 2 once in place */
    uint8_t story_part3_done;   /* $0079: counted up by kind $9B's part 3 at its end; part 1 waits for it */
    uint8_t story_part1;        /* $007A: counted up by part 1, cleared at its end; negative: parts 0 and 2 go on */
    uint8_t story_part2;        /* $007B: counted up by part 2; part 3 waits for it */
    uint16_t genie_screen_y;    /* $00B0: the Genie's screen (level $2F): its y, which its figures follow (kinds $59, $9E, $A4) */
    uint8_t ending_page;        /* $00EE: the ending's text page the task of its stage shows (EndingStageScroll sets it, EndingStageTextTask shows it) */
    uint8_t genie_screen_step;  /* $00B5: its step: 0 waits; positive or negative, the way its figures go on */
    uint16_t scene_walker_x;    /* $00A5: kind $8F's x pixels as it crosses, kept for the scene */
    uint8_t scene_count;        /* $00AD: a count the scene steps; kind $94 starts a spark at each new value */
    uint8_t scene_cue_first;    /* $00BD: a scene's first cue (kind $98 sets it when it is beaten) */
    uint8_t scene_cue;          /* $00BE: a scene's cue: its task or figures count it up or set it as the scene goes on */
    uint8_t scene_cue_bf;       /* $00BF: a scene's cue, counted up by Aladdin's scene code (level 5's end: after his pose) */
    uint8_t scene_cue_c3;       /* $00C3: a scene's cue, counted up as Aladdin starts walking in (level 5's end) */
    uint8_t scene_cue_c4;       /* $00C4: and as he walks */
    uint8_t scene_exits;        /* $147B: counted up as a scene or exit starts his walk off; nothing reads it */
    uint8_t scene_cue_2;        /* $00C0: a scene's second cue (level 5's closing scene: set as its map is rebuilt) */
    uint8_t scene_cue_close;    /* $00C1: nonzero, window effect 10's spot window closes (level 5's closing scene sets it) */
    uint8_t scene_cue_waited;   /* $00C2: counted up by a scripted actor when it has waited (kind $70's hit one, after $80 frames) */
    uint8_t scripted_cue;       /* $146C: counted up by scripted actors as the scene goes on (player/land_on_actor.c uses the word as a record mark) */
    uint8_t riser_send;         /* $1B1A: nonzero, kind $88 is sent up its course (another actor sets it) */
    uint8_t riser_course;       /* $1B1B: the course kind $88 is sent on */
    uint8_t scene_go_on;        /* $1B1F: kind $81's scene goes on once it is nonzero (kind $76 counts it up) */
    Actor *chain_head;          /* $1B14: the nine-piece chain's head (kind $73), which kind $81 builds it with */
    Actor *chain_tail;          /* $1B16: its tail */
    uint8_t chain_go;           /* $1B18: nonzero once the chain is built: its pieces (and the head, kind $73) start */
    uint8_t chain_round_or;     /* $1B1E: ORed with the round for the chain's pick lists (kind $73 sets 4 once hurt past 4) */
    uint8_t head_anim;          /* $1B20: the animation the chain's head should show */
    uint8_t head_anim_shown;    /* $1B21: the animation it was last started on */
    uint8_t head_cue;           /* $1B22: counted up when the head is done with its own turn (for the chain's piece) */
    uint8_t head_hit_frames;    /* $1B29: frames left of the head's show of being struck; its flash phase (bit 0) */
    uint8_t head_flash;         /* $1B2A: frames left of its flash; at 0 +$08 bits 4 and 7 cleared */
    uint8_t chain_untouchable;  /* $1B2C: nonzero: no touch tests on the head */
    uint8_t head_pose;          /* $1B35: index (by 4) of the touch place's offsets for the head's pose */
    uint8_t chain_step;         /* $1B19: a step the chain counts (StepCountUp/Down), then added to each follower's step */
    uint8_t chain_phase;        /* $1B1C: the chain's pattern: 0 the sweep, 1 the head's turn */
    uint8_t chain_round;        /* $1B1D: 0-3, a step each two phases */
    uint8_t rise_sounded;       /* $1B31: set once the head has risen past y $B0 (sound $49) */
    uint8_t close_count;        /* $1B32: counted up as the fight-won scene's closing list starts */
    uint8_t head_turns;         /* $1B33: the head's own-code turns taken, four then the long one */
    uint8_t first_sweeps;       /* $1B34: sweeps left that take no random pick */
    int32_t chain_rise_speed;   /* $1B2D-$1B2F: 24-bit, the piece's rise in the fight-won scene, down $20 a frame */
    uint8_t chain_head_struck;  /* $1B2B in play: counted up each time kind $73 (the chain's head) is struck below 0; nonzero,
                                   kind $A1 goes down untested (the player's fall check reads the same byte) */
    uint8_t boss_beaten;        /* $1B14 in play: kind $98 clears it as it starts and counts it up when beaten (the options
                                   screen and others use the same byte for their own) */
    uint16_t range_x;           /* $1A44: the point actors are kept in range of (FrameStep: the view's corner + $80) */
    uint16_t range_y;           /* $1A46 */
    uint16_t demo_frames_left;  /* $0341: frames the demo still plays */
    uint8_t pause_cooldown;     /* $000B: frames before Start can pause again */
    uint8_t level_exiting;      /* $1423: nonzero once the player has reached the level's exit (his exit walk) */
    uint8_t stages_ended;       /* $1454: counted up as a stage's exit is reached */

    /* -- actors -- */
    Actor actors[ACTOR_RECORDS];    /* $08DB: actors[0] the player's */
    Actor *free_pool[ACTOR_POOL_SIZE];  /* $15A2: the free records of the pool, a stack */
    int8_t free_pool_top;       /* $15E4: its top entry; -1 none (the original: its byte offset, negative none) */
    Actor *free_pool_b[ACTOR_POOL_B_SIZE]; /* $15DA: the second pool's */
    int8_t free_pool_b_top;     /* $15E6 */
    uint8_t kind_count[256];    /* $7E:FF00: by kind, how many are live */
    uint8_t rider_kind;         /* $146F: the kind of the actor carrying Aladdin (kind $2C); a guard's start clears it */
    uint8_t guard_count;        /* $1475: a guard's start count, from cartridge RAM by its kind (none on retail: open bus, $70, plus 1) */
    uint8_t guard_kind_times2;  /* $1476: the kind a guard was started as, times 2 */
    uint8_t flier_slots[3];     /* $1478: a guard's three kind $90 fliers, by their +$07: low four bits nonzero, fly on; how each ended ($80 the ground, $40 a wall, 0 its steps ran out) */
    Actor *draw_list[4][DRAW_LIST_MAX];    /* $1492: the four lists of the actors drawn this frame, 32 each at 256 x 224 (the original: $40 bytes each), more for a larger view (ActorsInView) */
    uint8_t draw_count[4];      /* $1592, 2 apart: each list's length */
    uint8_t sprite_flicker;     /* $032D: a frame counter (slot 0's turns): bit 0 set, actors with +$08 bit 4 not drawn this frame; bit 1, those with bit 5 flash */
    uint8_t placed[256];        /* $7E:C600: by placement, bit 0 placed, bit 7 never placed again; [255] $FF, children's */
    uint8_t anim_set_of_kind[256];  /* $7F:F000: by kind, its animation set ($FF none); LevelActorGraphicsLoad's marks meanwhile */
    uint8_t anim_set_place[256];    /* $7F:E000: by kind, its set's place in the level's list of sets (4: not listed) */
    uint16_t anim_set_pictures[16]; /* $7F:E100: by place, its picture list's start in actor_pictures */
    uint16_t anim_set_table[16];    /* $7F:E300: by place, its animation table's start in anim_data, in bytes */
    uint8_t actor_pictures[24576]; /* $7E:2000: the level's sets' picture lists (at most 22,329 B, levels 0-63); picture_gfx is an offset here */
    uint16_t anim_data[2048];   /* $7E:B000: the level's sets' animation tables and frames (at most 1,219 words): time low, picture high */
    /* by kind, its sprite graphics in the level */
    uint8_t kind_gfx_set[256];  /* $7F:E500: the animation set whose graphics are loaded for it (video/unpack.c); 0 none */
    uint32_t kind_look[256];    /* $7F:E700: its sprite attributes (palette in bits 9-11); bit 15 set once loaded; bits 16 up its slot when 5 or more */
    uint8_t kind_extra_slots[256]; /* $7F:E900: the palette slots it needs past its first (0-2) */
    uint8_t kind_palette[256];  /* $7F:EA00: its palette among the actors' palettes, by its placements' variant */
    uint16_t kind_slot[256];    /* $7F:EB00: the palette slot it holds (1-4, or more) */
    uint8_t palette_slot_users[SLOTS_MAX];    /* $15E9: per sprite palette slot (1 as 0), the actors holding it */
    uint8_t palette_slot_kind[SLOTS_MAX];     /* $15ED: per slot, the kind that claimed it */
} GameState;

extern GameState g;

#endif
