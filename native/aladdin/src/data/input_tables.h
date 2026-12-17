/*
 * input_tables.h: the input's own tables (the input session's file, stage 6).
 */
#ifndef ALADDIN_INPUT_TABLES_H
#define ALADDIN_INPUT_TABLES_H

#include <stdint.h>

/* the demos' pad scripts (system/input_modes.c) */
typedef struct DemoStep {
    uint16_t buttons;           /* pad 1's buttons the step holds: of B, Y, Select, Start and the directions */
    uint8_t frames;             /* how long it is held */
    uint8_t pad;
} DemoStep;

/* the entry at byte offset `at` of the scripts, as g.demo_input_at keeps it */
DemoStep demo_step_at(uint16_t at);
/* the entry after the one at `at` (the scripts' offsets wrap within their 256-byte page, as the original stepped them) */
uint16_t demo_step_next(uint16_t at);

#endif
