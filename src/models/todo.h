#ifndef CLOCK_C_TODO_H
#define CLOCK_C_TODO_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int64_t id;
    char   *title;
    bool    done;
    int64_t created_at;
} Todo;

Todo *todo_new(int64_t id, const char *title, bool done, int64_t created_at);
void  todo_free(Todo *todo);

#endif
