#include "core/session.h"

static int64_t g_active = 0;

int64_t session_active(void) {
    return g_active;
}

void session_set_active(int64_t id) {
    g_active = id;
}
