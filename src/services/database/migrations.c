#include "services/database/migrations.h"

#include <sqlite3.h>
#include <stdio.h>

#include "services/database/db_manager.h"

static const char *kSchema =
    "CREATE TABLE IF NOT EXISTS todos ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  title TEXT NOT NULL,"
    "  done INTEGER NOT NULL DEFAULT 0,"
    "  created_at INTEGER NOT NULL DEFAULT (strftime('%s','now'))"
    ");";

bool migrations_run(void) {
    sqlite3 *db = db_manager_handle();
    if (!db) return false;

    char *err = NULL;
    int rc = sqlite3_exec(db, kSchema, NULL, NULL, &err);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "migration failed: %s\n", err ? err : "(unknown)");
        sqlite3_free(err);
        return false;
    }
    return true;
}
