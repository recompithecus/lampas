/*
 * menu.c: the pause menu (menu.h).
 *
 * Items: the controls list, a row for each thing the pad does in the game (the directions, the four actions, Start: the
 * buttons that do nothing are not listed), each with its key and its controller button where the platform has a keyboard
 * (Windows, macOS, Linux) and its controller button alone elsewhere (controls_keys_listed); a cell chosen asks for the
 * next key (the key's cell) or controller button (the button's), which it takes, the button that had it taking the old
 * one. Then RESUME, DEFAULTS (the game's own keys and buttons), FULL SCREEN (full screen or a window, kept in the
 * settings) and QUIT (asks once more, saves the settings and ends the run through the engine). The menu's input is its
 * own and never goes through the bindings (controls_menu_read): the arrows, d-pad or stick move (left and right between
 * a row's cells), Enter or the controller's Start chooses, Escape or the controller's Back resumes; a click of the pointer
 * chooses what it is on and presses it. A cell chosen listens only once what chose it has been let go; Escape, the
 * controller's Back or a click cancels the listening (so the controller's Back cannot be given to a button; Select keeps
 * it). Buttons held as the menu shuts reach the game only once let go.
 *
 * The pictures are drawn once into images the engine lays over the window (menu_art.c): the panel at a whole number of
 * image pixels to a game pixel, kept for each; the changing parts (the list, items, hand) redrawn when they change.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/sound.h"
#include "data/level_tables.h"
#include "input/controls.h"
#include "nshvc/nshvc.h"
#include "pause/menu.h"
#include "pause/menu_art.h"
#include "pause/level_screen.h"
#include "pause/save_screen.h"
#include "pause/slot_grid.h"
#include "system/screen_mode.h"
#include "system/settings.h"
#include "system/state.h"
#include "system/system.h"

#define KEY_ESCAPE 0x1B
#define MAX_D 6                         /* the most image pixels to a game pixel (menu_art_layout) */
#define TINT 0xFF000000u
#define TINT_ALPHA 0.62f
enum { O_TINT, O_PANEL, O_TAGS };       /* the engine's overlay numbers the menu uses */

#define SOUND_MOVE 0x0C                 /* the options screen's cursor */
#define SOUND_OPEN 0x0E                 /* the original's pause sound */
#define LEVEL_NO_PAUSE_SOUND 0x12
#define COOLDOWN 0x10                   /* the original's, before Start can pause again */

static struct {
    int drawn;                          /* the overlays are set (menu_draw) */
    int open, requested, chosen, asking, quit_asked;
    int col;                            /* the chosen row's cell (MENU_COL_*); `asking` waits on this cell */
    int rows, row_button[MENU_ROWS];    /* the controls list: each row's pad button, an index of controls_buttons */
    int armed;                          /* what opened the menu is let go (MenuKeys.idle): its keys count */
    int listening;                      /* a cell asked for: what chose it is let go, the next press is the binding */
    MenuKeys keys;
    int capture_wait;                   /* updates until the save screen's picture is taken (see open_menu) */
    int pointer_down;
    float ox, oy, scale;                /* where the panel lies in the window, and its window pixels a game pixel */
    nshvc_image tint, panel[MAX_D + 1], dyn[MAX_D + 1];
    uint32_t *buf;                      /* the dynamic picture being drawn */
    int shown_d;
    MenuView shown;                     /* what the dynamic image shows now; shown_d 0: none */
} m = { .asking = -1 };

static void sound(unsigned char c) { SoundQueueAdd(c); }

/* ---- the picture ---- */

/* what the button does in the game: the four actions through the buttons the options screen gives them, and the rest */
static const char *action_name(uint16_t button)
{
    static const char *const actions[4] = { "JUMP", "DASH", "THROW", "HOVER" };
    unsigned k;

    for (k = 0; k < 4; k++)
        if (control_option_mask(g.kept_options[0], k) & button)
            return actions[k];
    switch (button) {
    case PAD_UP: return "LOOK UP";
    case PAD_DOWN: return "CROUCH";
    case PAD_LEFT: return "GO LEFT";
    case PAD_RIGHT: return "GO RIGHT";
    case PAD_START: return "MENU";
    default: return "UNUSED";
    }
}

static int button_index(uint16_t pad)
{
    int b;

    for (b = 0; b < CONTROLS_BUTTONS; b++)
        if (controls_buttons[b] == pad)
            return b;
    return -1;
}

/* the list's rows: the directions, the four actions through the buttons the options screen gives them, then Start */
static void list_rows(void)
{
    static const uint16_t dirs[4] = { PAD_LEFT, PAD_RIGHT, PAD_UP, PAD_DOWN };
    int i, k, b;

    m.rows = 0;
    for (i = 0; i < 4; i++)
        m.row_button[m.rows++] = button_index(dirs[i]);
    for (k = 0; k < 4; k++) {
        uint16_t mask = control_option_mask(g.kept_options[0], (unsigned)k);

        for (b = 0; b < CONTROLS_BUTTONS; b++) {
            int listed = controls_buttons[b] == PAD_START;      /* Start has its own row, last */

            if (!(controls_buttons[b] & mask))
                continue;
            for (i = 0; i < m.rows; i++)
                listed |= m.row_button[i] == b;
            if (!listed && m.rows < MENU_ROWS - 1)
                m.row_button[m.rows++] = b;
            break;
        }
    }
    m.row_button[m.rows++] = button_index(PAD_START);
}

/* s upper case, at most 10 letters (a cell's width), "-" when empty */
static void cell_text(char *out, const char *s)
{
    size_t n;

    if (!s || !*s)
        s = "-";
    for (n = 0; n < 10 && s[n]; n++)
        out[n] = s[n] >= 'a' && s[n] <= 'z' ? (char)(s[n] - 32) : s[n];
    out[n] = 0;
}

static void labels(MenuView *v)
{
    int i;

    v->rows = m.rows;
    v->keys = controls_keys_listed();
    for (i = 0; i < m.rows; i++) {
        int b = m.row_button[i];
        char name[12];

        strncpy(v->action[i], action_name(controls_buttons[b]), sizeof v->action[i] - 1);
        cell_text(v->key[i], nshvc_key_name((nshvc_key)controls_key(b)));
        controls_ctl_name(name, controls_ctl(b));
        cell_text(v->ctl[i], name);
    }
}

static void overlays_off(void)
{
    nshvc_image none = { 0 };
    uint32_t i;

    for (i = O_TINT; i <= O_PANEL + 1; i++)
        nshvc_overlay_set(i, none, NULL, 0);
}

/* In draw (not in update: the picture a draw shows may be an update behind the game's state, and the menu's images and
   overlays are its own, set here, outside the game's registered state): the menu laid over the window as it now is. */
void menu_draw(void)
{
    nshvc_display disp = nshvc_display_info();
    float l = disp.safe_left, t = disp.safe_top, w = (float)disp.width - disp.safe_left - disp.safe_right;
    float h = (float)disp.height - disp.safe_top - disp.safe_bottom, s, c[6];
    int d;
    MenuView v;

    if (slot_grid_is_open()) {           /* the save screen is over it */
        if (m.drawn) {
            overlays_off();
            m.drawn = 0;
        }
        return;
    }
    if (!m.open || m.capture_wait) {
        if (m.drawn) {
            overlays_off();
            m.drawn = 0;
        }
        return;
    }
    if (w <= 0 || h <= 0) {
        overlays_off();
        m.drawn = 0;
        return;
    }
    m.drawn = 1;
    menu_art_layout(l, t, w, h, &s, &d, &m.ox, &m.oy);
    m.scale = s;

    memset(&v, 0, sizeof v);
    v.chosen = m.chosen;
    v.col = m.col;
    v.asking = m.asking;
    v.quit_asked = m.quit_asked;
    v.full_offered = screen_mode_can_switch();
    v.music_on = settings_music();
    v.full_on = screen_mode_full();
    labels(&v);
    if (m.asking >= 0) {
        const char *what = m.col == MENU_COL_KEY ? "KEY" : "BUTTON";

        snprintf(v.hint, sizeof v.hint, "PRESS A %s FOR %s   %s CANCEL", what, v.action[m.asking], controls_back_name());
        if (menu_art_text_w(v.hint) > MENU_W - 24)      /* too wide for the panel: the row lit says which */
            snprintf(v.hint, sizeof v.hint, "PRESS A %s   %s CANCEL", what, controls_back_name());
    } else
        snprintf(v.hint, sizeof v.hint, "%s CHOOSE   %s RESUME", controls_confirm_name(), controls_back_name());

    if (!m.tint.id) {
        static const uint32_t black[4] = { TINT, TINT, TINT, TINT };

        m.tint = nshvc_image_create(2, 2, NSHVC_IMAGE_RGBA);
        nshvc_image_write(m.tint, black);
    }
    if (!m.panel[d].id) {
        uint32_t *px = calloc((size_t)MENU_W * d * (size_t)MENU_H * d, 4);

        if (!px)
            return;
        menu_art_static(px, d);
        m.panel[d] = nshvc_image_create((uint32_t)(MENU_W * d), (uint32_t)(MENU_H * d), NSHVC_IMAGE_RGBA);
        nshvc_image_write(m.panel[d], px);
        free(px);
        m.dyn[d] = nshvc_image_create((uint32_t)(MENU_W * d), (uint32_t)(MENU_H * d), NSHVC_IMAGE_RGBA);
    }
    if (m.shown_d != d || memcmp(&m.shown, &v, sizeof v) != 0) {
        uint32_t *px = calloc((size_t)MENU_W * d * (size_t)MENU_H * d, 4);

        if (!px)
            return;
        menu_art_dynamic(px, d, &v);
        nshvc_image_write(m.dyn[d], px);
        free(px);
        m.shown = v;
        m.shown_d = d;
    }
    c[0] = 0, c[1] = 0, c[2] = (float)disp.width, c[3] = 0, c[4] = 0, c[5] = (float)disp.height;
    nshvc_overlay_set(O_TINT, m.tint, c, TINT_ALPHA);
    c[0] = m.ox, c[1] = m.oy, c[2] = m.ox + MENU_W * s, c[3] = m.oy, c[4] = m.ox, c[5] = m.oy + MENU_H * s;
    nshvc_overlay_set(O_PANEL, m.panel[d], c, 1);
    nshvc_overlay_set(O_TAGS, m.dyn[d], c, 1);
}

/* ---- moving among the items ---- */

/* the item a move in direction dir goes to from item i; *col the row's cell, which left and right change on a row */
static int move(int i, int *col, uint16_t dir)
{
    int full = screen_mode_can_switch(), keys = controls_keys_listed();

    if (i < MENU_ROWS) {
        if (dir & PAD_UP)
            return i > 0 ? i - 1 : i;
        if (dir & PAD_DOWN) {
            if (i + 1 < m.rows)
                return i + 1;
            return keys && *col == MENU_COL_CTL ? MENU_DEFAULTS : MENU_RESUME;     /* the item under the cell */
        }
        if (keys)
            *col = *col == MENU_COL_KEY ? MENU_COL_CTL : MENU_COL_KEY;
        return i;
    }
    {
        /* RESUME DEFAULTS / SAVE MENU FULL SCREEN / QUIT: the neighbour in the direction, FULL SCREEN skipped where not offered */
        static const int col_of[MENU_ITEMS - MENU_ROWS] = { 0, 1, 0, 1, 0, 1 }, row_of[MENU_ITEMS - MENU_ROWS] = { 0, 0, 1, 1, 2, 2 };
        int c = col_of[i - MENU_ROWS], r = row_of[i - MENU_ROWS], j, best = i;

        if (dir & PAD_UP && r == 0) {   /* the list's last row, at the cell over the item */
            if (m.rows <= 0)
                return i;
            if (keys)
                *col = c ? MENU_COL_CTL : MENU_COL_KEY;
            return m.rows - 1;
        }
        if (dir & PAD_UP) r--;
        else if (dir & PAD_DOWN) r++;
        else c = !c;
        for (j = MENU_ROWS; j < MENU_ITEMS; j++) {
            if (j == MENU_FULL && !full)
                continue;
            if (row_of[j - MENU_ROWS] == r && col_of[j - MENU_ROWS] == c)
                return j;
            if (row_of[j - MENU_ROWS] == r && (dir & (PAD_UP | PAD_DOWN)) && best == i)
                best = j;
        }
        return best;
    }
}

/* ---- opening, shutting, choosing ---- */

static void open_menu(void)
{
    /* The saves' picture is the game as the real world stands. The picture on show when the menu opens is the runahead's ahead
       world (one update on) eased with the real one; only after two held updates does `between` hold the real world in both
       of its worlds, so the picture is taken in the second update after this one, and the menu's overlays are held back until
       then (menu_draw), so the picture read has no menu over it. */
    m.capture_wait = 2;
    m.open = 1;
    m.requested = 0;
    m.chosen = MENU_RESUME;
    m.col = controls_keys_listed() && controls_source() == CONTROLS_KEYBOARD ? MENU_COL_KEY : MENU_COL_CTL;
    list_rows();
    m.asking = -1;
    m.quit_asked = 0;
    m.armed = 0;
    m.shown_d = 0;
    if (g.level != LEVEL_NO_PAUSE_SOUND)
        sound(SOUND_OPEN);
    sound(SOUND_MUSIC_PAUSE);
}

static void shut(uint16_t held)
{
    m.open = 0;
    m.asking = -1;
    m.quit_asked = 0;
    controls_swallow(held);
    g.pause_cooldown = COOLDOWN;
    sound(SOUND_MUSIC_GO_ON);
}

/* the first key gone down this update that may take a button; 0 none */
static int key_taken(const nshvc_input *in)
{
    int vk;

    for (vk = 1; vk < 256; vk++)
        if (NSHVC_KEY_PRESSED(in, vk) && !controls_key_reserved(vk))
            return vk;
    return 0;
}

static uint16_t ctl_taken(const nshvc_input *in, uint16_t *last)
{
    uint16_t now = controls_ctl_buttons(in), press = (uint16_t)(now & ~*last);

    *last = now;
    return (uint16_t)(press & (uint16_t)-press);
}

/* returns 1 when the menu is shut by it */
static int activate(int item, uint16_t held)
{
    if (item != MENU_QUIT)
        m.quit_asked = 0;
    switch (item) {
    case MENU_RESUME:
        shut(held);
        return 1;
    case MENU_DEFAULTS:
        controls_defaults();
        settings_save();
        break;
    case MENU_SAVE:
        if (m.capture_wait) {           /* chosen before the picture was taken (a click): taken now */
            m.capture_wait = 0;
            save_screen_capture();
        }
        save_screen_open(SAVE_FROM_GAME);
        break;
    case MENU_MUSIC:
        settings_music_set(!settings_music());
        break;
    case MENU_FULL:
        screen_mode_set(!screen_mode_full());
        break;
    case MENU_QUIT:
        if (!m.quit_asked) {
            m.quit_asked = 1;
            break;
        }
        settings_save();
        nshvc_quit();
        break;
    default:
        m.asking = item;
        m.listening = 0;                /* it listens once what chose it is let go */
        break;
    }
    return 0;
}

int menu_is_open(void) { return m.open; }

void menu_request(void) { m.requested = 1; }

int menu_update(const nshvc_input *in)
{
    static uint16_t ctl_last;
    uint16_t held = controls_pad_raw(in);       /* the game's buttons, for what must not reach the game as the menu shuts */
    MenuKeys *k = &m.keys;
    int esc = NSHVC_KEY_PRESSED(in, KEY_ESCAPE) != 0, click = 0, item = -1, click_col = MENU_COL_CTL;

    controls_menu_read(in, k);
    if (m.open && m.capture_wait && --m.capture_wait == 0)
        save_screen_capture();
    if (save_screen_requested() && !slot_grid_is_open())
        save_screen_open(SAVE_FROM_TITLE);
    if (level_screen_requested() && !slot_grid_is_open())
        level_screen_open();
    if (level_screen_active()) {        /* the level select screen, from the title: the title is held; what shut it must not reach the game */
        int r = level_screen_update(in);

        if (r != LEVEL_SCREEN_OPEN)
            controls_swallow(held);
        SoundCommandSend();
        return 1;
    }
    if (slot_grid_is_open()) {          /* the save screen: the game is held; the menu stays as it was under it */
        int r = save_screen_update(in);

        if (r == SAVE_SCREEN_LOADED) {  /* the game is the one saved: the menu is shut without the pause's cooldown */
            m.open = 0;
            m.asking = -1;
            m.quit_asked = 0;
            controls_swallow(held);
            sound(SOUND_MUSIC_GO_ON);
            return 1;                   /* a load is the last thing its update does (snapshot.h) */
        } else if (r == SAVE_SCREEN_BACK) {
            controls_swallow(held);     /* what shut it must not reach the game or open it again */
            if (m.open)
                m.chosen = MENU_SAVE;
        }
        SoundCommandSend();
        return 1;
    }
    if (!m.open) {
        ctl_last = controls_ctl_buttons(in);
        m.pointer_down = (in->pointer.buttons & 1) != 0;
        if (!esc && !m.requested)
            return 0;
        open_menu();
        SoundCommandSend();
        return 1;
    }
    if (in->pointer.inside && (in->pointer.buttons & 1) && !m.pointer_down && m.scale > 0) {
        click = 1;
        item = menu_art_item_at((in->pointer.x - m.ox) / m.scale, (in->pointer.y - m.oy) / m.scale, m.rows,
                                controls_keys_listed(), screen_mode_can_switch(), &click_col);
    }
    m.pointer_down = (in->pointer.buttons & 1) != 0;
    if (!m.armed) {                     /* Enter, Start, Escape or Back that opened the menu is not a press in it */
        if (k->idle)
            m.armed = 1;
        k->confirm = k->back = 0;
        k->move = 0;
    }

    if (m.asking >= 0) {
        int vk;
        uint16_t ctl = ctl_taken(in, &ctl_last);

        if (!m.listening) {             /* what chose this cell (Enter, Start or a click) is still down: not its binding */
            if (k->idle && !m.pointer_down)
                m.listening = 1;
            ctl = 0;
        }
        if (k->back || click)           /* Escape or the controller's Back; neither can be given to a button */
            m.asking = -1;
        else if (!m.listening)
            ;
        else if (m.col == MENU_COL_KEY && (vk = key_taken(in)) != 0) {     /* the key's cell takes a key alone */
            controls_rebind_key(m.row_button[m.asking], vk);
            settings_save();
            m.asking = -1;
        } else if (m.col == MENU_COL_CTL && ctl) {                         /* the button's, a controller button alone */
            controls_rebind_ctl(m.row_button[m.asking], ctl);
            settings_save();
            m.asking = -1;
        }
        if (!click || item < 0) {
            SoundCommandSend();
            return 1;
        }
    } else {
        ctl_last = controls_ctl_buttons(in);
        if (k->back) {
            shut(held);
            SoundCommandSend();
            return 1;
        }
    }
    if (item >= 0) {
        if (item != m.chosen)
            m.quit_asked = 0;
        m.chosen = item;
        if (item < MENU_ROWS)
            m.col = click_col;
        sound(SOUND_MOVE);
        if (activate(item, held)) {
            SoundCommandSend();
            return 1;
        }
    } else if (k->move) {
        int col = m.col, to = move(m.chosen, &col, k->move);

        if (to != m.chosen || col != m.col)
            sound(SOUND_MOVE);
        m.chosen = to;
        m.col = col;
        m.quit_asked = 0;
    } else if (k->confirm) {
        sound(SOUND_MOVE);
        if (activate(m.chosen, held)) {
            SoundCommandSend();
            return 1;
        }
    }
    SoundCommandSend();
    return 1;
}
