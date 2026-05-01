#include "utils/duration.h"

#include <ctype.h>
#include <stdlib.h>

#define HOURS_PER_DAY 8
#define DAYS_PER_WEEK 5

static GQuark duration_error_quark(void) {
    return g_quark_from_static_string("clock-c-duration");
}

int64_t duration_parse(const char *s, GError **error) {
    if (!s) {
        g_set_error(error, duration_error_quark(), 0, "empty input");
        return -1;
    }

    double total = 0.0;
    const char *p = s;
    int seen = 0;

    while (*p) {
        while (isspace((unsigned char)*p)) p++;
        if (!*p) break;

        char *end = NULL;
        double n = strtod(p, &end);
        if (end == p) {
            g_set_error(error, duration_error_quark(), 0,
                        "expected number near '%s'", p);
            return -1;
        }
        p = end;
        while (isspace((unsigned char)*p)) p++;

        char unit = *p;
        double factor;
        switch (unit) {
            case 's': factor = 1;                                       break;
            case 'm': factor = 60;                                      break;
            case 'h': factor = 3600;                                    break;
            case 'd': factor = HOURS_PER_DAY * 3600;                    break;
            case 'w': factor = DAYS_PER_WEEK * HOURS_PER_DAY * 3600;    break;
            default:
                g_set_error(error, duration_error_quark(), 0,
                            "expected unit s/m/h/d/w after %g, got '%c'", n, unit);
                return -1;
        }
        p++;
        total += n * factor;
        seen = 1;
    }

    if (!seen) {
        g_set_error(error, duration_error_quark(), 0, "no value");
        return -1;
    }
    if (total < 0) total = 0;
    return (int64_t)total;
}
