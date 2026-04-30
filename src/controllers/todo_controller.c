#include "controllers/todo_controller.h"

#include <glib.h>

#include "services/database/repositories/todo_repo.h"

GPtrArray *todo_controller_list(void) {
    return todo_repo_list();
}

int64_t todo_controller_add(const char *title) {
    if (!title) return -1;
    gchar *trimmed = g_strstrip(g_strdup(title));
    if (*trimmed == '\0') {
        g_free(trimmed);
        return -1;
    }
    int64_t id = todo_repo_insert(trimmed);
    g_free(trimmed);
    return id;
}

bool todo_controller_set_done(int64_t id, bool done) {
    return todo_repo_set_done(id, done);
}

bool todo_controller_remove(int64_t id) {
    return todo_repo_delete(id);
}
