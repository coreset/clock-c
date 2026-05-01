#ifndef CLOCK_C_SESSION_H
#define CLOCK_C_SESSION_H

#include <stdint.h>

/* Tracks which todo is currently being timed (playing) so other components
 * — keystroke/click listeners, the Tracker view — can attribute events to
 * it. 0 means no todo is active. All access is from the main GTK thread. */

int64_t session_active(void);
void    session_set_active(int64_t todo_id);

#endif
