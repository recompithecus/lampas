/* The game consumes its own rows before runahead and the engine see argv. Keep operands of
   existing engine options opaque (an --input filename can itself begin with two dashes). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "system/launch_options.h"

static LaunchOption *rows;

void launch_register(LaunchOption *row)
{
    LaunchOption **p = &rows;
    while (*p && strcmp((*p)->name, row->name) < 0)
        p = &(*p)->next;
    row->next = *p;
    *p = row;
}

int launch_on_off(const char *value, int *out)
{
    if (strcmp(value, "on") && strcmp(value, "off"))
        return 0;
    *out = !strcmp(value, "on");
    return 1;
}

static int help(const char *unused)
{
    (void)unused;
    puts("Usage: aladdin [player options] [engine options]\nPlayer options (this launch only):");
    for (const LaunchOption *r = rows; r; r = r->next)
        printf("  %s%s%s  %s\n", r->name, r->metavar ? " " : "", r->metavar ? r->metavar : "", r->help);
    puts("Engine options: --headless --updates N --input FILE --shots DIR --sound FILE --inspect FILE");
    exit(0);
}
LAUNCH_OPTION(help, "--help", NULL, "Show this help and exit", help)

static int engine_operand(const char *arg)
{
    return !strcmp(arg, "--updates") || !strcmp(arg, "--input") || !strcmp(arg, "--shots") ||
           !strcmp(arg, "--sound") || !strcmp(arg, "--inspect");
}

void launch_parse(int *argc, char **argv)
{
    int keep = 1;
    for (int i = 1; i < *argc; i++) {
        char *arg = argv[i];
        const LaunchOption *r = rows;
        size_t n = strcspn(arg, "=");
        while (r && (strlen(r->name) != n || strncmp(arg, r->name, n)))
            r = r->next;
        if (r) {
            const char *v = NULL;
            if (r->metavar && !arg[n] && i + 1 < *argc && strncmp(argv[i+1], "--", 2))
                v = argv[++i];
            if (r->metavar && arg[n])
                v = arg + n + 1;
            if ((r->metavar ? !v || !*v : arg[n] != '\0') || !r->apply(v)) {
                fprintf(stderr, "expected %s%s%s (see --help)\n", r->name, r->metavar ? " " : "", r->metavar ? r->metavar : "");
                exit(2);
            }
        } else {
            argv[keep++] = arg;
            if (engine_operand(arg) && i + 1 < *argc)
                argv[keep++] = argv[++i];
        }
    }
    argv[keep] = NULL;
    *argc = keep;
}
