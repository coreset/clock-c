#ifndef CLOCK_C_TIMER_VIEW_H
#define CLOCK_C_TIMER_VIEW_H

#include <gtk/gtk.h>

/* Mirrors the todo list with a play/pause button + HH:MM:SS timer per row.
 * Timer state is in-memory and persists for the life of the widget. Only
 * one timer can run at a time — starting another auto-pauses the running
 * one. */
GtkWidget *timer_view_new(void);
void       timer_view_refresh(GtkWidget *view);

#endif
