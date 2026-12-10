/*
 * settings.h: what the player chooses in the menu and the game keeps between runs (settings.c): full screen or a window,
 * and the keys and controller buttons of pad 1. Kept in the engine's save folder as "options", apart from the original's
 * passwords (plan decision 4: passwords are the game's progress, there is no save file for it).
 */
#ifndef ALADDIN_SETTINGS_H
#define ALADDIN_SETTINGS_H

void settings_load(void);               /* in init: the saved bindings put on the controls, the saved window choice read */
int settings_full_screen(void);         /* 1 full screen (until the player chooses a window), 0 a window */
int settings_music(void);
void settings_music_set(int on);         /* explicit menu edit; supersedes launch override */
int settings_continue(void);             /* effective boot preference after settings_load */
int settings_full_screen_overridden(void);
void settings_full_screen_set(int on);  /* and saved */
int settings_continue_saved(void);
int settings_continue_toggle(void);     /* 0 if not saved; the row retains its old value */
int settings_save(void);               /* the choice and the controls as they are now */

#endif
