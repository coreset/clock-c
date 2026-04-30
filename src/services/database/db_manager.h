#ifndef CLOCK_C_DB_MANAGER_H
#define CLOCK_C_DB_MANAGER_H

#include <sqlite3.h>
#include <stdbool.h>

bool     db_manager_open(const char *path);
void     db_manager_close(void);
sqlite3 *db_manager_handle(void);

#endif
