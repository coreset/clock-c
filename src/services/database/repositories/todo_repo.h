#ifndef CLOCK_C_TODO_REPO_H
#define CLOCK_C_TODO_REPO_H

#include <glib.h>
#include <stdbool.h>
#include <stdint.h>

#include "models/todo.h"

GPtrArray *todo_repo_list(void);
int64_t    todo_repo_insert(const char *title);
bool       todo_repo_set_done(int64_t id, bool done);
bool       todo_repo_delete(int64_t id);

#endif
