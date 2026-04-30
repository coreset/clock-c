#include "services/database/db_manager.h"

#include <stdio.h>

static sqlite3 *g_db = NULL;

bool db_manager_open(const char *path) {
    if (g_db != NULL) {
        return true;
    }
    int rc = sqlite3_open(path, &g_db);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "sqlite3_open failed: %s\n", sqlite3_errmsg(g_db));
        sqlite3_close(g_db);
        g_db = NULL;
        return false;
    }
    return true;
}

void db_manager_close(void) {
    if (g_db != NULL) {
        sqlite3_close(g_db);
        g_db = NULL;
    }
}

sqlite3 *db_manager_handle(void) {
    return g_db;
}
