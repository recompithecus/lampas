#ifndef SYSTEM_COMPANION_H
#define SYSTEM_COMPANION_H

/* Off unless an endpoint is set at launch. Sample only the real world at the
   start of an update, after runahead_begin has put it back. */
void companion_start(void);
void companion_update(void);

#endif
