/* Apply in argument order, after the options file has supplied the base maps. */
#include <stdlib.h>
#include <string.h>

#include "input/controls.h"
#include "input/launch_bindings.h"
#include "system/launch_options.h"
#include "system/system.h"

static const struct { const char *name; uint16_t pad; } pads[] = {
    {"B", PAD_B}, {"Y", PAD_Y}, {"SELECT", PAD_SELECT}, {"START", PAD_START}, {"UP", PAD_UP},
    {"DOWN", PAD_DOWN}, {"LEFT", PAD_LEFT}, {"RIGHT", PAD_RIGHT}, {"A", PAD_A}, {"X", PAD_X}, {"L", PAD_L}, {"R", PAD_R}
};

typedef struct { int b, key; uint16_t code; } Binding;
static Binding *bindings;
static size_t count;

static int binding(const char *value, int key)
{
    size_t n = strcspn(value, "=");
    const char *hex;
    unsigned long code;
    if (!value[n])
        return 0;
    hex = value + n + 1;
    if (!*hex || strlen(hex) > 4 || hex[strspn(hex, "0123456789abcdefABCDEF")])
        return 0;
    code = strtoul(hex, NULL, 16);
    if (key ? controls_key_reserved((int)code) : !controls_button_valid((uint16_t)code))
        return 0;
    for (size_t p = 0; p < sizeof pads / sizeof *pads; p++) {
        if (strlen(pads[p].name) != n || strncmp(pads[p].name, value, n))
            continue;
        for (int b = 0; b < CONTROLS_BUTTONS; b++) {
            if (controls_buttons[b] != pads[p].pad)
                continue;
            Binding *more = realloc(bindings, (count + 1) * sizeof *more);
            if (!more)
                return 0;
            bindings = more;
            bindings[count++] = (Binding){ b, key, (uint16_t)code };
            return 1;
        }
    }
    return 0;
}

static int key(const char *value) { return binding(value, 1); }
static int button(const char *value) { return binding(value, 0); }
LAUNCH_OPTION(key, "--bind-key", "PAD=HEX", "Bind a pad button to an engine key code", key)
LAUNCH_OPTION(button, "--bind-button", "PAD=HEX", "Bind a pad button to a controller bit", button)

void launch_bindings_apply(void)
{
    for (size_t i = 0; i < count; i++) {
        Binding b = bindings[i];
        if (b.key)
            controls_launch_key(b.b, b.code);
        else
            controls_launch_ctl(b.b, b.code);
    }
    free(bindings);
    bindings = NULL;
    count = 0;
}
