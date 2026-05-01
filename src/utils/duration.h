#ifndef CLOCK_C_DURATION_H
#define CLOCK_C_DURATION_H

#include <glib.h>
#include <stdint.h>

/* Parse a Jira-style duration string into total seconds.
 *
 * Format: <number><unit> [<number><unit> ...]
 *   s = seconds
 *   m = minutes
 *   h = hours
 *   d = days   (8 hours)
 *   w = weeks  (5 days = 40 hours)
 *
 * Whitespace between groups is optional. Decimal numbers are accepted.
 * Examples: "30m", "1h30m", "1h 30m", "1.5h", "1w 2d 3h".
 *
 * Returns total seconds, or -1 on parse error (sets *error if non-NULL). */
int64_t duration_parse(const char *s, GError **error);

#endif
