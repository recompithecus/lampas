/*
 * video_internal.h: what video/'s files share, not for the rest of the game.
 */
#ifndef ALADDIN_VIDEO_INTERNAL_H
#define ALADDIN_VIDEO_INTERNAL_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "system/state.h"

/* video.c */
nshvc_tiles video_slot_tiles(unsigned slot); /* the tile set slot 5 or more draws from (slot_gfx.h): SLOT_SET_SLOTS slots of 64 tiles a set */
nshvc_tiles video_sprite_tiles(void);       /* the sprites' tile set (their names are its tiles 256 on) */
void video_mode7_off(void);                 /* DisplayDefaults: Mode 7's outside back to repeat, writes no longer reach it */
void video_mode7_build(const uint8_t *pixels, const uint8_t *cells);   /* Mode7ScreenSetup's picture: a byte a pixel, the plane's cells */

/* line_history.c: the heights list kept (at init); level $11's BG2 given its offset table (draw_layers) */
void line_history_init(void);
void line_history_offsets(nshvc_layer *l, int32_t orig_x, int32_t bg3_x, int32_t margin_y, int32_t tall);

/* arena_maps.c: level $11's fight drawn from maps wider than the console's */
void arena_maps_init(void);
void arena_maps_note(VideoMap map, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *words);
void arena_maps_update_end(void);
void arena_maps_level_maps_made(void);     /* the level's maps (re)made: the arena's are made again from them at the update's end */
int arena_maps_layer(int i, nshvc_layer *l);

/* lines.c: whether a mode effect that is on puts any line in mode `mode` */
int video_lines_have_mode(int mode);

/* lines.c: a window's left or right edge of the original's columns, in the picture's (the frame beside the screen) */
int32_t video_window_left(int32_t left);
int32_t video_window_right(int32_t right);
/* lines.c: the frame's window edges as a picture shows them, eased with the windows' steps (between.h) */
void video_window_edges(uint8_t e[4]);
/* lines.c, the developer's (between.c): the window edges' hash; the eased edges and which were too far to ease */
uint32_t video_lines_windows_hash(void);
void video_lines_windows_sample(uint32_t value[4 + 2 * 224], uint8_t far[4 + 2 * 224]);

/* video.c: a window use nibble of the original's and its logic, as the engine's bits */
uint8_t video_window_use(uint8_t nibble, uint8_t logic);

/* hud_layer.c: the text layer in a level (VIEW.md 6.2) */
void hud_layer_init(void);                  /* from video_init */
void hud_layer_write(unsigned x, unsigned y, unsigned n, const nshvc_map_entry *cells);   /* n cells of the text map's row y from column x on */
void hud_layer_set(nshvc_layer *l, int32_t scroll_x);   /* BG3 `l` drawn in a level's view, its corners' lines cut */
int32_t video_cropped_rows(void);          /* the split's dark rows cropped from the picture's top; 0 without the split */
void video_scroll_ease(void);              /* scroll.c: the positions eased while a picture draws between updates */
void video_scroll_keep(void);
int32_t video_layer_x_sub(int layer);     /* scroll.c: the eased places' fractions (256ths) while a picture draws */
int32_t video_layer_y_sub(int layer);
void video_scroll_check(float b, unsigned *checked, unsigned *wrong);   /* scroll.c: the developer's easing check */
void video_sprites_check(float b, unsigned *checked, unsigned *wrong);  /* video.c: the same for the sprites */              /* scroll.c: the picture's layer positions kept with the update before's world (between.h) */
void level_maps_keep(void);                /* level_maps.c: the same for the layers' maps */
int video_title_view(void);                 /* 1 while the title is the screen */
int video_level_view(void);                 /* 1 while a level is the screen: its view is the whole view, not the original's 256 x 224 */

/* scroll.c: the layers' positions as the NMI sent them */
void video_scroll_latch(void);              /* ScrollRegistersWrite (80:8793), from video_vblank */
int32_t video_layer_x(int layer);
int32_t video_layer_y(int layer);

/* uploads.c: what goes at the frame's end besides the sprites, the layer edges and the palette */
void VramListsUpload(void);                 /* 80:8883 */
void TextBufferPartsUpload(void);           /* 80:849E */

/* parallax.c */
void ParallaxUpdate(void);                  /* 81:C772 (ParallaxUpdateLong 81:C77B): the backdrop's scroll from the play field's */

/* scroll_layer.c */
void LayersCopyToVram(void);                /* 80:8366 */

/* lines.c: the per-line effects (state.h's LineEffect) */
void video_lines_send(uint32_t top);        /* from video_draw: each effect that is shown, from line `top` */
int video_lines_tile_mode(void);            /* the first mode other than 7 a per-line mode change gives (1 if none) */
uint32_t video_lines_colour_hash(void);     /* the developer's: the colour bands' lines (between.c) */
/* the places the effects take (the picture applies them in this order, a later place's lines over an earlier's) */
enum {
    LINES_PLACE_LEVEL = 1,                  /* the levels' own tables: 1, 2 and 3 */
    LINES_PLACE_DRIFT = 2,                  /* level 6's drifting backdrop bands */
    LINES_PLACE_BACKDROP = 4,               /* the backdrop's bands (BandTable's) */
    LINES_PLACE_TEXT_BANDS = 5,             /* the ending's text bands */
    LINES_PLACE_COLOUR_BANDS = 7,           /* level 6's colour bands */
    LINES_PLACE_WINDOWS = 4                 /* the window effects': the highest of 4-7 not shown */
};
void line_effect_set(int place, LineEffect effect); /* the effect set up in `place` (shown or not as it was) */
void line_effect_show(int place);
void line_effect_hide(int place);
void line_effect_made(LineEffect effect, int made); /* its lines made, or not (it sets nothing) */
void lines_window_row_set(LinesWindow *w, unsigned row, uint8_t left, uint8_t right);  /* the circle's and the waves' rows */
/* the engine's fields from the game's values a line: a mask of layers (bit 4 the sprites); a mode byte (bits 0-2 the
   mode, 3 BG3's priority, 4-7 BG1-4's 16 x 16 tiles) */
void lines_layers_make(LinesLayers *l, const uint8_t layers[PICTURE_LINES]);
void lines_mode_make(LinesMode *m, const uint8_t mode[PICTURE_LINES]);

/* parallax.c: level 6's drifting bands' heights from its table, their lines made (at x 0 until ParallaxDrift) */
void parallax_drift_bands_set(void);

#endif
