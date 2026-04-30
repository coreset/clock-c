#include "ui/widgets/tracker_view.h"

#include <gdk/gdk.h>

#include "services/input/keystroke_listener.h"

#define HISTORY_MAX 50

typedef struct {
    GtkWidget         *current;
    GtkWidget         *history_box;
    GtkWidget         *status;
    int                count;
    KeystrokeListener *listener;
} TrackerView;

static void record_key(TrackerView *tv, const char *label) {
    gtk_label_set_text(GTK_LABEL(tv->current), label);

    GtkWidget *row = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(row), 0.0);
    gtk_widget_add_css_class(row, "monospace");
    gtk_box_prepend(GTK_BOX(tv->history_box), row);
    tv->count++;

    while (tv->count > HISTORY_MAX) {
        GtkWidget *last = gtk_widget_get_last_child(tv->history_box);
        if (!last) break;
        gtk_box_remove(GTK_BOX(tv->history_box), last);
        tv->count--;
    }
}

/* Native (global) listener callback — runs on main thread. */
static void on_native_key(const char *name, gpointer user_data) {
    record_key((TrackerView *)user_data, name);
}

/* GTK in-window fallback. */
static gboolean on_gtk_key_pressed(GtkEventControllerKey *c, guint keyval,
                                   guint keycode, GdkModifierType state,
                                   gpointer user_data) {
    (void)c;
    (void)keycode;
    (void)state;
    const char *name = gdk_keyval_name(keyval);
    record_key((TrackerView *)user_data, name ? name : "?");
    return FALSE;
}

static void tv_destroy(gpointer data) {
    TrackerView *tv = data;
    if (tv->listener) {
        keystroke_listener_free(tv->listener);
    }
    g_free(tv);
}

GtkWidget *tracker_view_new(GtkWidget *window) {
    TrackerView *tv = g_new0(TrackerView, 1);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top(box, 18);
    gtk_widget_set_margin_bottom(box, 18);
    gtk_widget_set_margin_start(box, 18);
    gtk_widget_set_margin_end(box, 18);

    tv->status = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(tv->status), 0.0);
    gtk_label_set_wrap(GTK_LABEL(tv->status), TRUE);
    gtk_widget_add_css_class(tv->status, "dim-label");
    gtk_widget_set_visible(tv->status, FALSE);

    GtkWidget *caption = gtk_label_new("Latest key");
    gtk_widget_add_css_class(caption, "dim-label");
    gtk_label_set_xalign(GTK_LABEL(caption), 0.5);

    tv->current = gtk_label_new("—");
    gtk_widget_add_css_class(tv->current, "title-1");
    gtk_label_set_selectable(GTK_LABEL(tv->current), TRUE);

    GtkWidget *history_caption = gtk_label_new("History");
    gtk_label_set_xalign(GTK_LABEL(history_caption), 0.0);
    gtk_widget_add_css_class(history_caption, "dim-label");
    gtk_widget_set_margin_top(history_caption, 12);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);

    tv->history_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_top(tv->history_box, 6);
    gtk_widget_set_margin_bottom(tv->history_box, 6);
    gtk_widget_set_margin_start(tv->history_box, 6);
    gtk_widget_set_margin_end(tv->history_box, 6);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), tv->history_box);

    gtk_box_append(GTK_BOX(box), tv->status);
    gtk_box_append(GTK_BOX(box), caption);
    gtk_box_append(GTK_BOX(box), tv->current);
    gtk_box_append(GTK_BOX(box), history_caption);
    gtk_box_append(GTK_BOX(box), scroll);

    /* Try the OS-level listener first (captures keys system-wide). */
    GError *err = NULL;
    tv->listener = keystroke_listener_new(on_native_key, tv);
    if (!keystroke_listener_start(tv->listener, &err)) {
        gtk_label_set_text(GTK_LABEL(tv->status), err->message);
        gtk_widget_set_visible(tv->status, TRUE);
        g_clear_error(&err);

        keystroke_listener_free(tv->listener);
        tv->listener = NULL;

        /* Fallback: capture only while this window has focus. */
        GtkEventController *kc = gtk_event_controller_key_new();
        gtk_event_controller_set_propagation_phase(kc, GTK_PHASE_CAPTURE);
        g_signal_connect(kc, "key-pressed", G_CALLBACK(on_gtk_key_pressed), tv);
        gtk_widget_add_controller(window, kc);
    }

    g_object_set_data_full(G_OBJECT(box), "tracker-view", tv, tv_destroy);
    return box;
}
