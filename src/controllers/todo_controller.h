#ifndef CLOCK_C_TODO_CONTROLLER_H
#define CLOCK_C_TODO_CONTROLLER_H

#include <glib.h>
#include <stdbool.h>
#include <stdint.h>

GPtrArray *todo_controller_list(void);
int64_t    todo_controller_add(const char *title);
bool       todo_controller_set_done(int64_t id, bool done);
bool       todo_controller_remove(int64_t id);

#endif
