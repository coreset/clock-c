#include "services/database/repositories/todo_repo.h"

#include <sqlite3.h>
#include <stdio.h>

#include "services/database/db_manager.h"

static void todo_destroy_cb(gpointer data) {
    todo_free((Todo *)data);
}

GPtrArray *todo_repo_list(void) {
    GPtrArray *list = g_ptr_array_new_with_free_func(todo_destroy_cb);
    sqlite3 *db = db_manager_handle();
    if (!db) return list;

    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT id, title, done, created_at FROM todos "
        "ORDER BY done ASC, id DESC;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        fprintf(stderr, "prepare list failed: %s\n", sqlite3_errmsg(db));
        return list;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int64_t id            = sqlite3_column_int64(stmt, 0);
        const unsigned char *t = sqlite3_column_text(stmt, 1);
        int done              = sqlite3_column_int(stmt, 2);
        int64_t created       = sqlite3_column_int64(stmt, 3);
        g_ptr_array_add(list, todo_new(id, (const char *)t, done != 0, created));
    }
    sqlite3_finalize(stmt);
    return list;
}

int64_t todo_repo_insert(const char *title) {
    sqlite3 *db = db_manager_handle();
    if (!db || !title) return -1;

    sqlite3_stmt *stmt = NULL;
    const char *sql = "INSERT INTO todos (title) VALUES (?);";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        fprintf(stderr, "prepare insert failed: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_text(stmt, 1, title, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "insert failed: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    return sqlite3_last_insert_rowid(db);
}

bool todo_repo_set_done(int64_t id, bool done) {
    sqlite3 *db = db_manager_handle();
    if (!db) return false;

    sqlite3_stmt *stmt = NULL;
    const char *sql = "UPDATE todos SET done = ? WHERE id = ?;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) return false;
    sqlite3_bind_int(stmt, 1, done ? 1 : 0);
    sqlite3_bind_int64(stmt, 2, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}

bool todo_repo_delete(int64_t id) {
    sqlite3 *db = db_manager_handle();
    if (!db) return false;

    sqlite3_stmt *stmt = NULL;
    const char *sql = "DELETE FROM todos WHERE id = ?;";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) return false;
    sqlite3_bind_int64(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}
