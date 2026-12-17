/*
 * video.h: the picture. The game's tile sets, maps, palette and sprites are
 * engine objects; the game writes them when its graphics change, and
 * video_draw sets the whole picture from the game's state once a picture.
 *
 * The loop calls three things:
 *   video_init     from init: the engine objects made.
 *   video_vblank   from update, last, on each frame whose NMI is on: what the
 *                  game asked to go to the picture at the frame's end (the
 *                  frame's sprites and layer edges once the frame is built,
 *                  the value sequences' tiles, the text map and its parts,
 *                  the palette), written to the objects. Nothing runs between
 *                  the end of one update and the next one's tasks, so the
 *                  draw after it shows what the original showed in the frame
 *                  its NMI began.
 *   video_draw     from draw: the whole picture, from the fields of g the
 *                  original's NMI and IRQ copied to the PPU.
 *
 * The art. Each write names the tile set or map it writes (video_art.h: the
 * layers' tiles, the high set the sprites draw from, the text layer's 2-bit
 * tiles, a slot's tiles; a map and its cells), when the game changes it: an
 * actor's new picture goes to its sprite tiles at once. The cartridge's
 * upload tables give their places (data/ decodes the original's video
 * addresses once, there). The console let a word written for one place show
 * in another where a screen set a layer's tiles or map elsewhere; the one
 * such second place a picture shows is named where it is written (the title
 * and the Genie wheel draw a layer at 4 bits from the text layer's tiles:
 * game/title_task.c, game/genie_screen.c). Every engine write is held to the
 * update's end (between.h). Nothing is kept behind these writes: what the
 * original read back from video memory, its callers now pass
 * (Mode7ScreenSetup; Jeff, 2026-11-19).
 */
#ifndef ALADDIN_VIDEO_H
#define ALADDIN_VIDEO_H

#include <stdint.h>

#include "system/state.h"

void video_init(void);
struct View;
void video_view_adopt(const struct View *saved, unsigned slots_open);   /* a snapshot's view put in (system/snapshot.c) */
void video_mode7_rewrite(void);             /* Mode 7's engine objects written from the game's arrays */
void video_vblank(void);
void video_update_end(void);           /* at each update's end: Mode 7's changed art, held with the update's writes (between.h) */
void video_draw(void);

/* ---- writing the art (video.c) ---- */

/* `count` tiles of a set from tile `first`, planar in the original's byte order (32 bytes a 4-bit tile, 16 a 2-bit one) */
void video_tiles_put(VideoTiles set, unsigned first, const uint8_t *planar, unsigned count);
/* the sprite tiles of a look (slot_gfx.h) from its tile `first`: the high set's 256 + its tile base on, or a slot's own */
void video_sprite_tiles_put(uint32_t look, int first, const uint8_t *planar, unsigned count);
/* the cells x.., y.. (w x h) of a map, a word a cell, row by row; or all one word */
void video_map_put(VideoMap map, unsigned x, unsigned y, unsigned w, unsigned h, const uint16_t *words);
void video_map_fill(VideoMap map, unsigned x, unsigned y, unsigned w, unsigned h, uint16_t word);
/* the cells x.., y.. (w x h) of the text layer's map, row by row */
void video_text_put(unsigned x, unsigned y, unsigned w, unsigned h, const TextCell *cells);
/* the cell a map word of the cartridge's names (tile bits 0-9, palette 10-12, priority 13, the flips 14 and 15) */
static inline TextCell text_cell(uint16_t word)
{
    return (TextCell){ .tile = word & 0x3FF, .palette = word >> 10 & 7, .priority = word >> 13 & 1,
                       .hflip = word >> 14 & 1, .vflip = (uint8_t)(word >> 15) };
}
/* an upload of the text map's bytes from byte `at` (two a cell, the low first) to its places, made from the cells */
void video_places_put_text(const VideoPlaces *places, unsigned at);
/* an upload of the cartridge's tables: its bytes to its places; and the bytes it takes */
void video_places_put(const VideoPlaces *places, const uint8_t *bytes);
unsigned video_places_bytes(const VideoPlaces *places);
/* the fixed upload number `number` (1-11) of the table at $80:B630, at once (VideoUploadNumbered, uploads.c) */
void VideoUploadNumbered(uint8_t number);

/* ---- screen set-up (video/screen_setup.c, vram_copy.c, unpack.c, mode7.c) ---- */

void ScrollStateClear(void);                /* 81:96CB */
void DisplayDefaults(void);                 /* 81:9865 */
void video_view_level(void);         /* a level starts loading: the view from the window (view.h), before its limits are set */
void video_view_still(void);               /* a still screen starts (DisplayDefaults): the view from the window, unless a level is loading */
void video_view_follow(void);              /* at an update's start: the view follows the window (VIEW.md 4.8) */
void video_view_level_done(void);          /* the level's screen is set up: a later DisplayDefaults is a still screen */
void video_title_view_set(int on);          /* the title is the screen (TitleTask: 1) or no longer (DisplayDefaults: 0): its picture is not cut to the original's frame (VIEW.md 6.5) */
void video_level_view_set(int on);          /* a level is the screen (LevelScreenSetup: 1) or no longer (DisplayDefaults: 0): the effects and the text layer take the level's view */
void VramCopy(int entry);               /* 81:F5DC: entry of the first copy table (the record's X / 7) */
void VramCopy2(int entry);              /* 81:F60D: entry of the second */
void CopyEntryAsTiles(unsigned table, int entry, VideoTiles set, unsigned first);  /* an entry's bytes as tiles of `set` from `first`,
                                                                                    not where the table puts them (a second place a
                                                                                    screen shows) */
void UnpackSet(int set);                /* 81:BAF1: loads packed set `set` */
void AnimSetGraphicsUnpack(uint8_t set);    /* 81:BA9E */
void LevelGraphicsLoad(void);               /* 81:B92D: g.level's graphics */
/* 81:AF3B Mode7ScreenSetup: Mode 7 from the picture the caller names (data.h's Mode7Screen): the original reads its
   256 tiles and 32 x 32 map back from video memory and converts them; game.dat holds the result (Jeff, 2026-11-19).
   Declared here as Mode7ScreenSetup once the title's call passes them; until then it is video_mode7_screen_setup. */
void video_mode7_screen_setup(Mode7Screen screen);
void Mode7ScreenSetup(uint8_t row_flag);    /* the title's call until then: system/'s placeholder */

/* ---- palettes (video/palette.c, palette_cycles.c) ---- */

void PaletteLoad(int set);              /* 81:98C5 */
void PaletteSave(uint16_t first, uint8_t count);         /* 81:9DAA: palettes first.. kept to fade from */
void PaletteFadeStep(int8_t step, uint8_t count);       /* 81:9DCD */
void LevelPalettesLoad(void);               /* 81:86BF */
void PaletteCycleStart(uint8_t slot, uint8_t cycle);    /* 81:EC8E */
void PaletteCyclesStep(void);               /* 81:EC98: once a frame */

void Mode7Rotate(uint8_t angle);            /* 81:B1CD: 256 to a turn */

/* ---- 16 x 16 blocks of map words (video/tile_blocks.c) ---- */

void TileBlockQueue(VideoMap map, unsigned x, unsigned y, uint16_t t);     /* 81:A287: four, two by two, at cell x, y */

/* ---- sprites (video/oam.c) ---- */

void OamResize(void);                      /* the view changed in play: the list sized for the new view, its contents kept */
void OamInit(void);                        /* at init, after view_init: the sprite list, sized for the view */
const nshvc_sprite *OamSprites(void);
const uint8_t *OamSpriteOwners(void);
const int16_t (*OamSpriteAnchors(void))[2];
const int32_t (*OamSpriteAnchorsFx(void))[2];   /* the same in 256ths of a pixel */  /* each sprite's actor's screen place as drawn (the picture's easing) */     /* each sprite's actor record, as far as g.sprite_count (the picture's easing) */      /* the frame's sprites, as far as g.sprite_count */
const uint8_t *video_layer_tiles(uint32_t *count);   /* the scroll layers' tile set as the game wrote it, 32 bytes a tile, planar (level_fill.c) */
const uint16_t *video_map_words(VideoMap map, uint32_t *w, uint32_t *h);   /* a map's words as the game wrote them, row by row (the map dump) */
size_t oam_snapshot_size(void);             /* the frame's sprites kept by the snapshot (oam.c) */
size_t oam_snapshot_save(uint8_t *out);
int oam_snapshot_check(const uint8_t *in, size_t len);
void oam_snapshot_load(const uint8_t *in);
uint32_t OamSpriteCapacity(void);          /* how many the list holds */
void OamBufferClear(void);                  /* 81:95D5 */
void OamBuildBegin(void);                   /* 81:9230 */
void OamDrawActors(void);                   /* 81:9258 */

/* ---- the text layer (video/tilemap.c, screen_tasks.c) ---- */

void TextLayerFill(TextCell cell);          /* 81:95B8 */
void TextLayerClear(void);                  /* 81:95C8 */
void VramFillMap(VideoMap map, uint16_t entry);   /* 81:95F5: the map's first 32 x 32 page (the record's $4000, $4800) */
void TextLayoutShow(int layout);        /* 81:972D: bit 7 blanks it */
void TextLayoutShowFirst(uint8_t layout);   /* 81:9718: and the text map's first part sent */
void TextLayoutShowSecond(uint8_t layout);  /* 81:971F */
void TextLayoutShowThird(uint8_t layout);   /* 81:9726 */
void TextLayoutDrawBig(uint8_t layout);     /* 81:979A */
void TextLayerClearFront(void);             /* 81:9607 */
void TextNumberTwoDigits(uint8_t number, uint16_t at);   /* 83:8BDE: at the text map's byte offset `at` */
void PaletteSaveReversed(uint8_t palette);  /* 81:9CA6 */
void PaletteFromRom(uint8_t rom, uint8_t palette);      /* 81:9941: palette 4 + `palette` */
void PaletteWhite(uint8_t palette);         /* 81:9CD7 */
void PaletteRestoreReversed(uint8_t palette);   /* 81:9CF1 */
struct Actor;
void ActorPaletteFromRom(const struct Actor *a, uint8_t rom);   /* 81:9903 */

/* ---- the scroll layers (video/scroll_layer.c) ---- */

void BgFollowLayers(void);                  /* 81:8568 */

void LayersFill(void);                      /* 81:C060 */

/* The task entries of video/ (the colour fades, the palette sequence, the
   brightness tasks, the Mode 7 zoom, the window effects) are in
   video/video_tasks.h, which needs system/task.h. */

/* ---- the sprite palette slots (video/tile_slots.c), for actor/ ---- */
int TileSlotClaim(uint8_t kind, Actor *a);  /* 82:ABCE: a free palette slot, tried from 4 down to 1, for `kind` and `a` (its slot, look; the kind's slot and look; the slot's user and kind); 0 claimed, -1 none */
void TileSlotFill(uint8_t kind);            /* 82:AB77: the kind's palette (32 bytes at its kind_palette * 32 in the actors' palettes) into its slot's place in g.palette; palette_upload up */

/* ---- the per-line effects (video/lines.c, window_effects.c) ---- */
void CircleRowsFill(unsigned rows, uint8_t left, uint8_t right);    /* 82:870D: the circle's window on its first `rows` rows from `left` to `right` (the Genie screen's) */
void Level6LinesSetUp(void);                /* level 6's: its main-screen layers' table and its drifting bands, shown */
void Level11LinesSetUp(void);               /* level $11's three tables, set up (kind $81 shows them) */
void BackdropBandsShow(void);               /* the backdrop's bands on BG2's x, shown alone (levels 0, 2, 3) */

/* ---- the circle wipe (video/circle_wipe.c) ---- */
int CircleWipeStep(uint16_t radius, uint16_t x, uint16_t y);   /* 81:B264: the circle of that radius round the level point x, y into the circle's window (g.circle_window, which window effect 2 shows); 1 when drawn */
void ActorCircleWipeStep(Actor *a);         /* 83:EAAF: a's radius (+$45) one more and the circle round it (8 pixels up) drawn */

/* ---- an actor's own pictures (video/actor_pictures.c), for actor/ ---- */
void ActorPictureSend(Actor *a);            /* 81:949E: with flags bit 6 and its picture changed, its picture to its sprite tiles
                                               from its own list (a->own_pictures) */
void ActorPictureSendFromKind(Actor *a);    /* 81:9527: as ActorPictureSend, the parts' sources offsets in the actor's kind's unpacked graphics (kind $73's) */
void ActorPictureQueue(Actor *a);           /* 81:94A4: its picture, when it has changed, to its tile slot */

/* ---- for map/ (video/scroll_layer.c, level_blocks.c) and the camera (video/camera.c) ---- */
void BlockSourceAdd(uint16_t source);           /* 81:C025: g.block_sources[g.block_sources_end++] = source,
                                                   the screen's block list (its number * $80) */

int16_t BlockAt(uint16_t x, uint16_t y);    /* 81:CB24: the screen map's entry for the block at x, y; negative empty */
void CameraStopAcross(void);                /* 81:CA84 */
void CameraStopUpDown(void);                /* 81:CADA */
void ActorYHistoryPush(const Actor *a);     /* 84:8EBD */
int RiserFuture(int16_t *out, int n);       /* the riser's next n heights as a copy of it flies on (actor/kind88.c; native only) */
int16_t line_history_floor_height(int32_t c);   /* a wide view's floor height left or right of the original's screen, as drawn (line_history.c; native only) */
#define ARENA11_X 0x0200            /* level $11's arena: the view's x kind $81 locks it at (arena_maps.c) */
void LineHistoryClear(void);                /* level $11's heights list made all 0, as its row (line_history.c) */
uint16_t RandomFromList(uint8_t list);      /* 81:AE8A: an entry (low byte) and the byte after it */
void ScrollUpdate(void);                    /* 81:C5A4: the play field's scroll for this frame, by g.scroll_kind */

/* wanted */
void LevelActorGraphicsLoad(void);          /* 81:B9F4: the level's actors' sprite graphics (LevelRamSetup) */
/* (levels and screens: defined in video/hud.c, for LevelLoad and the play loop) */
void HudRedrawAll(void);                    /* 81:F433 */
void HudRefresh(void);                      /* 81:F456: once a frame of play */

#endif
