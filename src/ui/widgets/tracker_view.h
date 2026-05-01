#ifndef CLOCK_C_TRACKER_VIEW_H
#define CLOCK_C_TRACKER_VIEW_H

#include <gtk/gtk.h>

/* Returns a view widget showing the latest key the user pressed, a mirrored
 * per-todo activity list (keystroke + click counters + inactivity-beep
 * duration), and a recent key history. Captures keys/clicks system-wide
 * via the OS input layer, falling back to in-window capture if that fails. */
GtkWidget *tracker_view_new(GtkWidget *window);

/* Rebuild the mirrored todo list. Call when todos change. */
void tracker_view_refresh(GtkWidget *view);

#endif
