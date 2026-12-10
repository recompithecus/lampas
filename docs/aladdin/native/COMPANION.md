# Read-only state feed (v1)

Off by default. Start the game with `--companion-socket "$XDG_RUNTIME_DIR/play.sock"` or `--companion-socket 127.0.0.1:7614`. A launcher can set `ALADDIN_COMPANION_SOCKET` instead. The flag wins. Neither setting changes a save or the options file. A bind error disables the listener, not the game. On Windows this version reports the feature as unavailable.

Use a Unix stream socket in a private directory. The socket is created with group/other permissions masked, and removed on normal exit if still the same inode. The game never removes a file or steals another listener to bind. After an unclean exit the owner may need to remove the old socket. TCP accepts a loopback host (including `localhost` or `[::1]`) and a decimal port, **not** a public or wildcard address. Local processes able to connect can read the stream. For a second device use an authenticated tunnel; for example, on the device `ssh -NT -L 127.0.0.1:7614:127.0.0.1:7614 USER@GAMEHOST`. Direct LAN listening would require pairing and is not part of v1. No socket accepts commands.

## Wire contract

Both transports carry exactly the same UTF-8 JSON objects terminated by LF. Connect at any time; no handshake, request or write is needed. The first complete line is the version announcement and the current snapshot. Refuse an unknown `version` (major). Ignore unknown fields for the same major. Breaking changes to types, units, timing or meanings need a new major. One line is under 768 bytes in v1. Buffer to LF, not a `recv` boundary. Discard an incomplete last line on disconnect. Reconnect to the latest state; there is no history.

`update` is the engine's update number **at entry**. The game has restored the real world after the last predicted picture. It has not sampled this update's keys, changed the menu, followed a window resize or stepped again. Thus even a held, loaded or paused update has one snapshot. In a trace that logs *after* a step, trace `u=N` corresponds to snapshot `update=N+1`. The game time axis is `update / 60` seconds, not wall time or the number of pictures. A new process starts a new axis.

There are four client slots. The game accepts at most one connection per update and closes excess connections. It never waits for room to write, or reads input. An unread line still in the kernel's send buffer can arrive late. When a send would block before writing a byte, the game skips the new line for that client. After a short send, it retains only the unsent suffix and never starts another line before finishing it. `dropped` is cumulative for this connection; a gap of *n* updates adds *n* drops. Other clients continue normally. A client that needs the freshest state should drain its receive buffer and display the last complete snapshot.

Example (one line; integers in level pixels, top left origin, +y down):

```json
{"version":1,"update":100,"screen":"story","level_id":5,"level_name":"LEVEL 2.2","player":{"x":3636,"y":328,"facing":"right"},"view":{"x":3520,"y":184,"w":384,"h":224},"level_size":{"w":3840,"h":768},"hud":{"health":3,"lives":3,"apples":10,"gems":0,"continues":3},"pause_menu_open":false,"dropped":0}
```

`screen` is `title` (includes boot/logo and the title's saved-games grid), `play`, `story` (including in-level scripted scenes), `genie`, `paused`, `level_select`, `ending`, `continue` or `transition`. There is no playable overworld map; the Genie screen is between levels. The native port removed the old stage-clear password/map screen. See `DEPARTURES.md` §8. The numeric `level_id` is always the actual level register; it can be reused for a screen or still contain the level being left. **Do not infer a playable world from the ID alone.** `player`, `view`, `level_size`, `hud` and `level_name` are null outside a built playable level. During an in-level scene or a gameplay pause they still describe the underlying world. A free player record yields a null `player` even when the level exists.

## Field sources

Paths below are under `native/aladdin/src`. `system/state.c` defines `g`; `system/state.h` names its original work-RAM fields. Nothing is read from disk or looked up by process address in an update.

| Field | Variable, file and interpretation | Original routine or native source |
|---|---|---|
| `version`, `dropped` | Protocol constant and `Client.dropped`, `system/companion.c`. Not game data. | Native transport |
| `update` | `nshvc_updates()`, `system/main.c:update`, after `runahead_begin()` | Engine counter, not the wrapped NMI byte `$032E` |
| `level_id` | `g.level`, `$035E`; `game/progress.c` | `81:8157 LevelFromProgress` |
| `level_name` | `data/level_tables.h`: `progress_level(progress_first(part)+stage)` resolves the **loaded ID**, even if the exit has advanced `g.progress_*`. Stage limits from `level_select_last_stage`; `game/beaten.c:BeatenTitle` for FINAL/BONUS. Same caption format as `system/saves.c:caption`. No place names invented. | `80:A0B1 LevelNumberText`, `81:8157 LevelFromProgress`; see `LEVELSELECT.md` §1 |
| `screen` / world validity | Native `level_screen_active()` and `menu_is_open()` first. Slot 0's `g.tasks[0].entry` (`system/task.h`), opening story level `$35`; `video_level_view()`, `video_title_view()` (`video/hud_layer.c`), built `g.map_level == g.level` (`map/level_map.c`). In playable levels, `$1430 g.player_scene` or the player's scene resume blocks (`player/player_code.c`, `player/player.h`). | `81:87EF LevelScreenSetup`, `81:BEEF LevelMapBuild`, `81:8191 PlayLoopStart`, `80:9C91 TitleTask`, `80:AC87 OpeningStory`, `81:F10D StoryCardTask`, `80:A63B GenieScreen`, `80:B2E3 ContinueScreenTask`, `80:AF42 EndingStory`, `82:B29C EndingStagesTask`, `81:E864 PlayerFrameWork` |
| `player.x`, `.y`, `.facing` | `g.actors[0]`, the record at `$08DB`; `x/y` at `+$0B/+$0E`, whole pixels of 16.8, fractional byte omitted. `view_pos` orders x as signed in wide views. `facing` (`+$14`) 0 right, nonzero left. Not the sprite's flip or test-box centre. | `player/frame.c:81:E864 PlayerFrameWork`, `81:CB3B PlayerStart` in `player/player_starts.c` |
| `view.x`, `.y`, `.w`, `.h` | Whole pixels of `g.layers[0].scroll_x/y` (`$1772/$1776`) minus `view.dx/dy`; dimensions `view.w/h`. `video/view.h`, `system/saves.c:saves_capture`. This is the wide **logic** view including margins and the top rows cropped by the renderer; not a window/surface size or a predicted/shaken picture. | Play-field scroll, `video/scroll_layer.c`; wide view native (`VIEW.md` §§4.1, 4.4) |
| `level_size.w`, `.h` | `data/level_maps.c:level_map_layout_columns/rows(g.level, 0)` times 256, main map only. Excludes decorative wide margins. Camera limits can be changed by scenes and are not map sizes. | `81:BFEE ScreenMapLayout`, layouts table `$80:E460` |
| `hud.health`, `.lives` | `g.health` `$0367` and `g.lives` `$0364`: current marks and lives including current life. Not lagging `*_shown` copies. The HUD lives digit normally displays one fewer. | `video/hud.c:81:F456 HudRefresh`, `81:F47F HudDigitRefresh`; `game/progress.c:81:8118 NewGameState` |
| `hud.apples`, `.gems` | `g.apples` `$0369`, `g.hud_count_2` `$036B`, each decoded from two packed decimal digits. Gems are the HUD counter, not the separate set-gem tally. | `video/hud.c:81:F4F6 HudCount1Show`, `81:F521 HudCount2Show`; `actor/kind35.c:83:BBF2 Kind35Start` |
| `hud.continues` | `g.continues` `$035B`. No running score field: the native HUD has no score (`HudSixDigitsShow` is unused). | `game/continue_screen.c:80:B441 ContinuesShow` |
| `pause_menu_open` | `pause/menu.c:m.open` via the read-only `menu_is_open()` getter. True also under its SAVE MENU; false on a grid opened directly from the title. Not the last pad bit or original `$0405`. | Native pause menu, requested by `game/pause.c:PauseCheck` |

## Read and check

`native/checks/companion/read.py ENDPOINT --wait 30 --count 1800 >30s.jsonl` reads 30 seconds of game updates from a normally draining client. The reader rejects an unknown major or an unaccounted update gap. Both it and `check_replay.py` have Nix shebangs. A player need not install either script to run the game.

For an identity check, run a frame-indexed replay twice with `ALADDIN_DEV_TRACE=1 ALADDIN_DEV_STATE_HASH=1`, same build, view, input and disposable save copy. Turn the socket on only for the second run and attach the reader before play. Use `check_replay.py CAPTURE ON_GAME_LOG --identity OFF_GAME_LOG`. It checks motion and level changes against the engine trace, and checks for at least 3,000 consecutive matching hashes with the reader connected. The hash is the existing `native/checks/runahead/state.sh` oracle, not a hash of the JSON. It normalizes pointers and excludes `g.line_data` as documented in `video/between.c:between_saved_hash`; it includes registered state, map words and headless sound. `ALADDIN_DEV_COMPANION_TIME=1` adds clocks around fan-out and reports median and maximum microseconds for each of the first four full groups of 1,000 client-bearing updates, on exit.
