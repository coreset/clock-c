#include "models/todo.h"

#include <glib.h>

Todo *todo_new(int64_t id, const char *title, bool done, int64_t created_at) {
    Todo *t = g_new0(Todo, 1);
    t->id = id;
    t->title = g_strdup(title);
    t->done = done;
    t->created_at = created_at;
    return t;
}

void todo_free(Todo *todo) {
    if (!todo) return;
    g_free(todo->title);
    g_free(todo);
}
