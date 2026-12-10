/*
 * settings.c: the "options" save (settings.h). Bytes: size, version, full screen, then the twelve keys, then the twelve
 * controller buttons as 16-bit little endian. A file of another size or with bindings that are not valid (controls_valid)
 * is left out whole and the defaults stand.
 */
#include <string.h>

#include "input/controls.h"
#include "nshvc/nshvc.h"
#include "system/launch_options.h"
#include "system/settings.h"

#define LEGACY_SIZE (3 + CONTROLS_BUTTONS + 2 * CONTROLS_BUTTONS)
#define SIZE (LEGACY_SIZE + 1)
#define VERSION 2

static const char NAME[] = "options";
static int full_screen = 1;             /* full screen until the player chooses a window (Jeff, 2026-11-22) */
static int saved_continue;            /* off in version 1 and on a fresh install */
static int launch_continue = -1;
static int launch_full = -1;
static int loaded;

static int set_launch_full(const char *value) { return launch_on_off(value, &launch_full); }
LAUNCH_OPTION(full, "--full-screen", LAUNCH_ON_OFF, "Start full screen or in a window", set_launch_full)

static int continue_on(const char *v) { (void)v; launch_continue = 1; return 1; }
static int continue_off(const char *v) { (void)v; launch_continue = 0; return 1; }
LAUNCH_OPTION(resume, "--continue", NULL, "Start in the newest used save slot", continue_on)
LAUNCH_OPTION(boot, "--no-continue", NULL, "Start normally even if Continue is saved on", continue_off)

int settings_continue(void) { return launch_continue < 0 ? saved_continue : launch_continue; }
int settings_full_screen_overridden(void) { return launch_full >= 0; }

int settings_save(void)
{
    uint8_t f[SIZE], stored[SIZE + 1];
    int b;

    f[0] = SIZE;
    f[1] = VERSION;
    f[2] = (uint8_t)full_screen;
    for (b = 0; b < CONTROLS_BUTTONS; b++) {
        uint16_t c = controls_saved_ctl(b);

        f[3 + b] = (uint8_t)controls_saved_key(b);
        f[3 + CONTROLS_BUTTONS + 2 * b] = (uint8_t)c;
        f[4 + CONTROLS_BUTTONS + 2 * b] = (uint8_t)(c >> 8);
    }
    f[LEGACY_SIZE] = (uint8_t)saved_continue;
    return nshvc_save_write(NAME, f, sizeof f) == 0 && nshvc_save_read(NAME, stored, sizeof stored) == sizeof f &&
           !memcmp(f, stored, sizeof f);
}

void settings_load(void)
{
    uint8_t f[SIZE + 1], keys[CONTROLS_BUTTONS];
    uint16_t ctl[CONTROLS_BUTTONS];
    int b;

    loaded = 1;
    int n = nshvc_save_read(NAME, f, sizeof f);
    if (n == SIZE && f[0] == SIZE && f[1] == VERSION && f[LEGACY_SIZE] <= 1)
        saved_continue = f[LEGACY_SIZE];
    else if (n != LEGACY_SIZE || f[0] != LEGACY_SIZE || f[1] != 1)
        return;
    full_screen = f[2] != 0;
    memcpy(keys, f + 3, sizeof keys);
    for (b = 0; b < CONTROLS_BUTTONS; b++)
        ctl[b] = (uint16_t)(f[3 + CONTROLS_BUTTONS + 2 * b] | f[4 + CONTROLS_BUTTONS + 2 * b] << 8);
    if (controls_valid(keys, ctl))
        controls_set(keys, ctl);
}

int settings_full_screen(void)
{
    if (!loaded)
        settings_load();
    return launch_full < 0 ? full_screen : launch_full;
}

/* The row describes the next launch, not the policy already used for this boot. */
int settings_continue_saved(void) { return saved_continue; }
int settings_continue_toggle(void)
{
    saved_continue = !saved_continue;
    if (settings_save()) return 1;
    saved_continue = !saved_continue;
    return 0;
}

void settings_full_screen_set(int on)
{
    if (!loaded)
        settings_load();
    launch_full = -1;
    if (full_screen == (on != 0))
        return;
    full_screen = on != 0;
    settings_save();
}
