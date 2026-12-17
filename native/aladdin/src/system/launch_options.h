/* One-launch options: register a row at file scope in the module that owns it.
   Example: LAUNCH_OPTION(socket, "--companion-socket", "PATH", "State socket", set_path)
   set_path(const char *value) returns 1 if accepted, 0 for a usage error. A NULL
   metavar means no argument (the callback gets NULL). Values live until exit.
   Callbacks set launch state only: the engine and the save folder are not open. */
#ifndef SYSTEM_LAUNCH_OPTIONS_H
#define SYSTEM_LAUNCH_OPTIONS_H

#include <stddef.h>

typedef struct LaunchOption {
    const char *name, *metavar, *help;
    int (*apply)(const char *value);
    struct LaunchOption *next;
} LaunchOption;
void launch_register(LaunchOption *row);
#define LAUNCH_OPTION(id, name, metavar, help, apply) \
    static void __attribute__((constructor)) register_launch_##id(void) { \
        static LaunchOption row = { name, metavar, help, apply, NULL }; \
        launch_register(&row); \
    }
#define LAUNCH_ON_OFF "on|off"
int launch_on_off(const char *value, int *out);
/* Removes game options in place, leaving the engine arguments alone. Exits for help or usage errors. */
void launch_parse(int *argc, char **argv);

#endif
