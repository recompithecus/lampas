# The pause menu, controller mapping, full screen and quit

Jeff, 2026-11-22 and 2026-11-23 ("it should open from start. The original pause should be deprecated."): the pause menu and controller mapping of Stunt Race FX in Aladdin, in Aladdin's own look, with the same
controller picture; full screen by default with a window available; a way to quit. Start and Escape open it, in place of the
original's pause.

Jeff, 2026-11-30: the controller picture and its tags are replaced by a plain list of the controls, in the same look
(Items, below).

## What it does

- **Opening.** Start during play, where the original paused (`game/pause.c`, `PauseCheck`: full brightness, no demo, nothing
  blocking, the cooldown run out), and Escape on any screen. Escape (or the controller's Back) or RESUME shuts it; Start confirms in it, and the press that opened it is held back until let go. The original's pause is retired: `PauseCheck` no longer freezes tasks or shows PAUSED (the `PAUSED` text layout, the frozen task states and the pause mode are not used). `PauseCheck` keeps the original's tests
  and asks the menu to open (`menu_request`) in place of freezing the tasks and showing PAUSED.
- **Holding the game.** While the menu is open `update` does not step the game (`system/main.c`: `menu_update` returns 1), so
  the tasks, the frame counts and the picture stand where they were, as the original's frozen tasks left them. The sound goes
  on: the menu queues the original's pause sound ($0E, not on level $12) and the music pause ($F3), and sends the queue itself
  each held update (`SoundCommandSend`); it queues $F4 and sets the original's cooldown ($10) when it shuts. Buttons held as it
  shuts reach the game only once let go (`controls_swallow`). With no menu opened the game is exactly as before.
- **Items.** The controls list (Jeff, 2026-11-30: "Remove the controller from the pause screen and instead just have a simple
  modern list of controls configuration with what they do and what button is mapped to them"): a row for each thing the pad
  does in the game, GO LEFT, GO RIGHT, LOOK UP, CROUCH, then JUMP, DASH, THROW and HOVER through the buttons the options
  screen gives them, then MENU (Start). Each row shows the key and the controller button bound to it under the headings KEY
  and BUTTON on Windows, macOS and Linux, and the controller button alone on iOS and Android (Jeff: "Keyboard and controller
  on platforms supporting both (Windows, Mac, Linux), otherwise just controller"; `controls_keys_listed`, by the platform the
  game is built for, not by whether a keyboard is attached). The buttons that do nothing in the game (L, X and Select with
  the options screen's first control type) are not listed; their keys and buttons still work and still take part in swaps.
  With no controller connected the BUTTON column names the buttons as an Xbox controller does (the engine names the bits by
  those places). Under the list: RESUME; DEFAULTS (the game's own keys and buttons back); SAVE MENU (the save slots' screen,
  SAVES.md); FULL SCREEN ON or OFF (not offered where the window cannot switch); QUIT; MUSIC ON or OFF. The items lie RESUME DEFAULTS / SAVE
  MENU FULL SCREEN / QUIT MUSIC.
- **Remapping.** Pad 1 only: the game reads one pad and pad 2's buttons do nothing in it. A cell chosen (Enter, the
  controller's Start, or a click) asks for that cell's device alone: the KEY cell for the next key, the BUTTON cell for the
  next button on any controller ("PRESS A KEY FOR JUMP   ESC CANCEL"; the cell reads PRESS); a press on the other device is
  not taken. It listens only once what chose it is let go, so that Enter or Start is never taken as the binding. Escape, the controller's Back or a click cancels; so the controller's Back cannot be given to a button (Select keeps
  it), as Escape cannot on the keyboard. A key or button another had goes to the button whose own was taken (a swap), so each
  keeps one of each. Escape, Tab, F11 and F12 cannot be taken. Right Shift is also Select until the key is given to another
  button.
- **Input.** The menus' input never goes through the bindings (`controls_menu_read`): the arrows, d-pad or left stick move
  among the items (up and down the list's rows, left and right between a row's KEY and BUTTON cells, down from the last row
  to RESUME under KEY or DEFAULTS under BUTTON, then among RESUME and DEFAULTS, SAVE MENU and FULL SCREEN, QUIT and MUSIC), Enter or
  the controller's Start chooses, Escape or the controller's Back goes back; a click of the pointer chooses and presses what
  it is on (a row's cell, the nearer cell on the rest of the row, an item). The menu opens on RESUME with the KEY cell
  current when the keyboard was used last and the BUTTON cell when a controller was. Remapping a game button cannot change a menu. Hints name the device last used: ENTER
  and ESC on the keyboard, the controller's own labels (Xbox, PlayStation, Nintendo or generic, from the engine) otherwise;
  never the game's buttons (Jeff, 2026-11-23).
- **Full screen.** Full screen until the player chooses a window, then as they left it: the choice is saved, and a switch made
  by the system's own keys (the View menu, F11, Alt+Enter) is saved too (`system/screen_mode.c`, as Stunt Race FX's
  `display.c`). Nothing is offered where the engine cannot switch (`full_screen_switch` 0).
- **Quit.** QUIT asks once more (it reads REALLY QUIT; moving off it or shutting the menu undoes the ask), then saves the
  settings and ends the run through `nshvc_quit`. Stunt Race FX's desktop menu has no quit and its items do not ask; the
  iPhone menu quits the race at once. Here a second press is asked because the original's progress is passwords, so a quit
  from the middle of a level loses the level.
- **Saved.** One file, `options` in the engine's save folder (`system/settings.c`): full screen and the keys and controller
  buttons. A file of another size, or with bindings that are not valid, is ignored whole. This is the first file the game
  saves (plan decision 4 kept progress to passwords; Jeff allowed this file, 2026-11-23). Everything the game saves (this file, and the saved games and beaten-levels files on the branches that add them) goes through the engine's save API, so it all follows the folder below. The folder is the game's own, not the system's: see "Where the game saves" below.

## Where the game saves

Jeff, 2026-11-23: "make sure save data goes in the game's directory, not OS folders, so it's properly portable." The game
sets `nshvc_game.save_in_game_folder = 1` (`system/main.c`; the engine's API 6.12, `nativeshvc/docs/api.md` section 8, no engine
change), so what it saves sits beside the program and copying the two together carries the options (and, once merged, the
saved games and progress) to another place or machine.

| Host | Folder |
|---|---|
| macOS | `aladdin-save` beside `aladdin.app` (not inside: writing in a signed bundle breaks its signature). A bare executable: `save` beside it |
| Windows | `save` beside `aladdin.exe` |
| Linux | `save` beside the program (the folder `/proc/self/exe` is in) |
| iOS (and Android) | the exception: an app cannot write beside itself, so the flag is ignored and the files are in the app's own container (Application Support on iOS) |
| headless | `build/aladdin/save` under the folder the program is run from, unchanged (the flag is ignored) |
| any host with `PORT_SAVEDIR` | that folder, whatever else is set; nothing is chosen, copied or reported |

The engine makes the folder at the first start, checks it by writing and removing a test file, and writes its own
`.carried-over` marker and (on Windows) `log.txt` in it. A packager keeps `aladdin-save` or `save` when it replaces a build and ships a build without one.

**Open for Jeff (engine behaviour the game does not control; neither is optional in the engine today).**

1. **The fallback.** When the place cannot be written the saves go to the old system folder instead, and the engine
   writes one line to stderr (`log.txt` on Windows): `nativeshvc: cannot write in <folder>, so saves stay in <system folder>`. The
   player is not told in the game. It triggers when the folder cannot be made or a file cannot be created in it: macOS, `aladdin.app` run from a
   mounted disk image, from the read-only copy Gatekeeper runs a quarantined app from (app translocation, until the player moves it), or
   from `/Applications` by a player who is not an administrator; Windows, `Program Files` without rights or a read-only drive;
   Linux, a read-only install, an AppImage (its mount is read-only, the folder beside the program is the mount) or a package-owned folder.
   This departs from "not OS folders". The alternative is to tell the player and not save, which needs an engine
   change (a new request in `ENGINE_REQUESTS.md`); not built, since it is Jeff's call.
2. **The carry-over.** The first time the game's folder is used, flat files in the old system folder are copied into it
   (never over a file there, never deleted or changed in the old folder), and `.carried-over` is left so it happens once. A
   Mac that has run the game before therefore gets its old `options` in `aladdin-save` at the next start. If Jeff does not want this, it is also an engine change.

## Where the game saves: as built (2026-11-23)

Built against engine `134e2a2` (API 6.12; every build folder of this worktree has `NSHVC_ROOT` at `../nativeshvc`, a
checkout on its main). The game's change is the one line in `system/main.c`. The check scripts `native/checks/view/same.sh` and
`native/checks/pause_check/hold.sh` now give each run its own `PORT_SAVEDIR` inside their output folder: before, every
headless run created `build/aladdin/save` beside the build it ran from, shared by all runs of that build.

Checked (macOS, arm64, Metal build and the headless build; the options written by the pause menu's code path: Escape, Right,
B on DEFAULTS in the first level of play p0-0, which calls `settings_save`; `CFFIXED_USER_HOME` pointed at a scratch folder so
the system folder was a scratch one):

- Headless run of the app's program from a scratch folder: `options` (39 bytes) and `.carried-over` appear in `aladdin-save` beside the
  .app, and nothing in the scratch system folder. The same in a window (`--updates 6520`, no `--headless`). The real
  `~/Library/Application Support/aladdin/options` was only read by the migration check (a first run with it as the source copied it: "carried 1 save file(s)") and keeps its md5 and date.
- The folder copied elsewhere with the app, its `options` changed to bind B to V: with Z the menu stays open (the game held:
  6,433 trace lines), with V it shuts (6,507); the original folder with Z shuts (6,507). So the copy reads the file beside it.
- Read-only folder with the app and no `aladdin-save`: the stderr line above, and `options` written in the system folder; nothing beside the app.
- `PORT_SAVEDIR`: the file is written there and `aladdin-save` is not made.
- `same.sh` (the same headless build on both sides, since the flag does nothing there): 21 runs, 0 differ; no `build` folder is left beside the build and no run shares a save folder with another (42 folders, all empty). `hold.sh`: exit 0, 299 updates compared, the game held for 51.
- Windows (Direct3D 12, cross-built, run headless on the VM): `save\options` (same 39 bytes, md5 identical to the Mac's) and `.carried-over`, `log.txt` beside `aladdin.exe`; `%APPDATA%\aladdin` gained nothing (it holds the `log.txt` of earlier runs). The folder copied to another place with its `options` changed (B bound to V) read it: Z left the file as it was, V rewrote it to the defaults (md5 as the original's).

Not run: Windows read-only place (Program Files) and Windows in a window; Linux and iOS (read from the engine's code only: Linux `/proc/self/exe`'s folder, iOS the container); a mounted disk image or app translocation on macOS (the read-only case above stands for them: the engine tests only whether it can write); Stunt Race FX or the engine's own tests (the engine was not changed); the saved-games and beaten-levels files, which are on unmerged branches (their code calls only `nshvc_save_read` and `nshvc_save_write`, read with `git grep`, so they follow the folder).

## Look

The text is the game's 8 x 8 text tiles (unpack set 1, the tiles the original's options screen put at $5000), the hand is that
screen's cursor (tiles $7E, $02-$04, $12-$14, the title menu's mark too), and the colours are the palettes that screen loaded (set $08: the gold of its
items, the cream, the pink of its title, the glove's blue), all read from the cartridge through the data layer (the options screen itself is gone from the title menu: DEPARTURES.md section 7)
(`pause/menu_art.c`). The frame, the list's chosen-row bar and its cells are drawn from the gold's colours: the headings in
the title's pink, the actions in gold (cream on the chosen row), each binding in cream in a cell framed in the gold's dark,
the chosen cell framed in its light and mid, PRESS in pink while a cell asks. Stunt Race FX's controller picture
(`SNES_controller.svg`, `pad_art.c`, `pad_glyphs.c`) is gone with the tags (2026-11-30).

The title menu's second and third choices are SAVED GAMES (the save slots' screen) and LEVEL SELECT, which does nothing yet (DEPARTURES.md section 7); the pause menu is the game's only menu of settings.

The save slots' screen is built from this menu's drawing kit (`menu_art.h`: panel, text, hand, box, blit) and its panel (352 x 282), in `slot_grid.[ch]` (a reusable grid) and `save_screen.[ch]` (the slots). The text tiles are the original's, whose punctuation is not at ASCII's places; `menu_art.c` maps the marks it needs (: . , - ? ! ' ( ) = ), so a `-` (a key with no name) no longer shows the multiply sign.

Not done: the password screen's flourishes (a graphic of the screen, not text) are not in the frame, and Stunt Race FX's
blurred picture behind its panel is not used: the picture stands under a darkening.

## Layout and scale

The panel is 352 x 282 game pixels. It is drawn at a whole number of image pixels to a game pixel (1 to 6) and laid at a whole
number of window pixels to a game pixel where the window allows, so its pixels stay square and sharp; in a window too small
for that it is scaled down. It does not depend on the view's shape (256 x 224 or wider): it is the window's.

## Checks

- `native/checks/view/same.sh` at 256x224 with no menu opened: 21 runs, 0 differ.
- `native/checks/pause_check/hold.sh BIN`: a play run as it is and with the menu opened (Escape) and shut again at an update
  where no key is held; the game does not step while open and the traces after it are the plain run's, update for update.
- `pause_check menu BASE.ppm W H CHOSEN OUT.ppm [ctl]` (`pause_check.c`, built by `build.sh`): the menu over a game picture
  in a window of a given size, the list with the default bindings; CHOSEN a row (its KEY cell, `b` its BUTTON cell, `p` asking)
  or an item; `ctl` the list as on iOS and Android. The menu's overlays are not in the engine's `--shots` pictures, so this
  is how the menu is seen without a window.
- The controls list (2026-11-30, macOS arm64 Metal build, run headless): `hold.sh` exit 0, 299 updates compared, the game
  held for 51. A scripted rebind in p0-0 (Escape at 6433, Up five times to JUMP, Enter, a controller's East button, then V;
  Right, Enter, the C key, then the controller's North button; Escape) left `options` with B's key V and button North, X's
  button South (the swap) and every other binding the default: the East press while the KEY cell asked and the C key while
  the BUTTON cell asked were not taken. The pointer's hit test on the list checked at 13 points (cells, the rest of a row,
  the gaps, a short list, the items).
- By hand, in a window on a Mac: Escape opens it, Down and B move and choose, FULL SCREEN switched to full screen and back
  and the saved file followed, QUIT asked then ended the program.

## Launch preferences

`aladdin --help` lists the player flags. Each applies before the first update and only to this launch. The pause menu and QUIT save the player's preferences, not the temporary maps or display choice. An explicit edit in the menu is still saved. During a `--full-screen` launch, window-manager changes are local to that session unless FULL SCREEN is explicitly chosen in the menu.

`--bind-key PAD=HEX` and `--bind-button PAD=HEX` use the game's binding swap rule, in argument order. PAD is B, Y, SELECT, START, UP, DOWN, LEFT, RIGHT, A, X, L or R. HEX is a Windows virtual key code on every host (`--bind-key B=56` for V), or one `NSHVC_CTL_*` bit (`--bind-button B=0008` for North). The same reserved keys as in the menu are refused. `--runahead 0|1` overrides `ALADDIN_RUNAHEAD`; the usual guards for developer tools still apply. `ALADDIN_VIEW` and the simulated-window settings are developer checks, not display preferences.

**Continue** is Off by default and applies next launch. In the pause menu open SAVE MENU. Move down from the lower row of slots and choose CONTINUE ON NEXT LAUNCH (or click it) to toggle and save immediately. The row always shows the saved value, not this boot’s override. It fits between the cells and the hint on the game’s save screen, leaving the title grid and the main pause controls untouched. As an offline developer tool, close the game and run `python3 native/aladdin/tools/set_continue.py /path/to/save/options on` (or `off`). If the file does not exist, save preferences once first. `--continue` or `--no-continue` wins for a single launch. Version 2 of `options` appends the saved Continue byte (0 or 1) after the bindings; version 1 still loads, with Continue off. Simply starting the game does not upgrade the file.

**Music** (default On) occupies the spare right cell beside QUIT, without moving the list, hint or other items.
Choose MUSIC to switch it and save immediately. `--music on|off` instead sets it only for this launch. The menu
shows the effective choice; choosing MUSIC explicitly supersedes a launch override. Remaps, display edits and QUIT
save the stored music choice, not the flag. Version 3 of `options` appends one music byte (0 off, 1 on) after the
version-2 Continue byte; older files mean music On and are not upgraded until a save. See [SOUND.md](SOUND.md#music-preference-and-short-cues)
for what counts as music.
