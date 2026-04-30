#ifndef CLOCK_C_TRACKER_VIEW_H
#define CLOCK_C_TRACKER_VIEW_H

#include <gtk/gtk.h>

/* Returns a view widget that displays the latest key the user pressed
 * along with a recent history. Installs a key event controller on
 * `window` so keys are captured no matter which tab is focused. */
GtkWidget *tracker_view_new(GtkWidget *window);

#endif
