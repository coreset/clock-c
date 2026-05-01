#include "ui/widgets/tracker_view.h"

#include <gdk/gdk.h>
#include <stdint.h>
#include <stdio.h>

#include "controllers/todo_controller.h"
#include "core/session.h"
#include "models/todo.h"
#include "services/input/keystroke_listener.h"
#include "utils/duration.h"

#define HISTORY_MAX 50

typedef struct {
    int64_t  key_count;
    int64_t  click_count;
    int64_t  inactivity_seconds;   /* 0 = beep disabled */
    int64_t  current_period;       /* current period (halves while polling) */
    gboolean poll_enabled;
    gint64   last_activity_us;
    gint64   last_beep_us;
    gchar   *duration_text;        /* persisted across re-renders */
} TrackerStats;

static void stats_free(gpointer p) {
    TrackerStats *st = p;
    if (!st) return;
    g_free(st->duration_text);
    g_free(st);
}

typedef struct {
    GtkWidget         *current;
    GtkWidget         *list_box;
    GtkWidget         *history_box;
    GtkWidget         *status;
    int                history_count;
    GHashTable        *stats;      /* int64_t* -> TrackerStats* */
    KeystrokeListener *listener;
    guint              tick_source;
    int64_t            last_active;
} TrackerView;

typedef struct {
    TrackerView *tv;
    int64_t      todo_id;
} RowCtx;

static TrackerStats *get_or_create_stats(TrackerView *tv, int64_t id) {
    TrackerStats *st = g_hash_table_lookup(tv->stats, &id);
    if (!st) {
        st = g_new0(TrackerStats, 1);
        st->last_activity_us = g_get_monotonic_time();
        int64_t *key = g_new(int64_t, 1);
        *key = id;
        g_hash_table_insert(tv->stats, key, st);
    }
    return st;
}

static void update_row_for(TrackerView *tv, int64_t id) {
    for (GtkWidget *row = gtk_widget_get_first_child(tv->list_box);
         row != NULL;
         row = gtk_widget_get_next_sibling(row)) {
        RowCtx *ctx = g_object_get_data(G_OBJECT(row), "row-ctx");
        if (!ctx || ctx->todo_id != id) continue;

        GtkWidget *kl = g_object_get_data(G_OBJECT(row), "k-label");
        GtkWidget *cl = g_object_get_data(G_OBJECT(row), "c-label");
        TrackerStats *st = g_hash_table_lookup(tv->stats, &id);
        char buf[32];
        snprintf(buf, sizeof(buf), "K: %" G_GINT64_FORMAT, st ? st->key_count : 0);
        gtk_label_set_text(GTK_LABEL(kl), buf);
        snprintf(buf, sizeof(buf), "C: %" G_GINT64_FORMAT, st ? st->click_count : 0);
        gtk_label_set_text(GTK_LABEL(cl), buf);
        return;
    }
}

static void record_history(TrackerView *tv, const char *label) {
    gtk_label_set_text(GTK_LABEL(tv->current), label);

    GtkWidget *row = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(row), 0.0);
    gtk_widget_add_css_class(row, "monospace");
    gtk_box_prepend(GTK_BOX(tv->history_box), row);
    tv->history_count++;

    while (tv->history_count > HISTORY_MAX) {
        GtkWidget *last = gtk_widget_get_last_child(tv->history_box);
        if (!last) break;
        gtk_box_remove(GTK_BOX(tv->history_box), last);
        tv->history_count--;
    }
}

static void on_key_event(const char *name, gpointer user_data) {
    TrackerView *tv = user_data;
    record_history(tv, name);

    int64_t active = session_active();
    if (active != 0) {
        TrackerStats *st = get_or_create_stats(tv, active);
        st->key_count++;
        gint64 now = g_get_monotonic_time();
        st->last_activity_us = now;
        st->last_beep_us = now;
        st->current_period = st->inactivity_seconds;
        update_row_for(tv, active);
    }
}

static void on_click_event(const char *btn_name, gpointer user_data) {
    (void)btn_name;
    TrackerView *tv = user_data;

    int64_t active = session_active();
    if (active != 0) {
        TrackerStats *st = get_or_create_stats(tv, active);
        st->click_count++;
        /* Mouse clicks do NOT reset the inactivity timer (per spec). */
        update_row_for(tv, active);
    }
}

static gboolean on_gtk_key_pressed(GtkEventControllerKey *c, guint keyval,
                                   guint keycode, GdkModifierType state,
                                   gpointer user_data) {
    (void)c;
    (void)keycode;
    (void)state;
    const char *name = gdk_keyval_name(keyval);
    on_key_event(name ? name : "?", user_data);
    return FALSE;
}

static gboolean on_tick(gpointer data) {
    TrackerView *tv = data;
    int64_t active = session_active();

    /* Reset on transition into/out of an active todo. */
    if (active != tv->last_active) {
        if (active != 0) {
            TrackerStats *st = get_or_create_stats(tv, active);
            gint64 now = g_get_monotonic_time();
            st->last_activity_us = now;
            st->last_beep_us = now;
            st->current_period = st->inactivity_seconds;
        }
        tv->last_active = active;
    }

    if (active != 0) {
        TrackerStats *st = g_hash_table_lookup(tv->stats, &active);
        if (st && st->inactivity_seconds > 0) {
            int64_t period = st->poll_enabled ? st->current_period : st->inactivity_seconds;
            if (period < 1) period = 1;
            gint64 elapsed = (g_get_monotonic_time() - st->last_beep_us) / G_USEC_PER_SEC;
            if (elapsed >= period) {
                gdk_display_beep(gdk_display_get_default());
                st->last_beep_us = g_get_monotonic_time();
                if (st->poll_enabled) {
                    int64_t next = st->current_period / 2;
                    if (next < 1) next = 1;
                    st->current_period = next;
                }
            }
        }
    }
    return G_SOURCE_CONTINUE;
}

static void on_duration_changed(GtkEditable *e, gpointer user_data) {
    RowCtx *ctx = user_data;
    const char *text = gtk_editable_get_text(e);
    TrackerStats *st = get_or_create_stats(ctx->tv, ctx->todo_id);
    GtkWidget *poll = g_object_get_data(G_OBJECT(e), "poll-check");

    g_free(st->duration_text);
    st->duration_text = g_strdup(text ? text : "");

    if (!text || *text == '\0') {
        st->inactivity_seconds = 0;
        st->current_period = 0;
        st->poll_enabled = FALSE;
        gtk_widget_remove_css_class(GTK_WIDGET(e), "error");
        gtk_widget_set_tooltip_text(GTK_WIDGET(e), NULL);
        if (poll) {
            gtk_check_button_set_active(GTK_CHECK_BUTTON(poll), FALSE);
            gtk_widget_set_sensitive(poll, FALSE);
        }
        return;
    }

    GError *err = NULL;
    int64_t secs = duration_parse(text, &err);
    if (secs > 0) {
        gint64 now = g_get_monotonic_time();
        st->inactivity_seconds = secs;
        st->current_period = secs;
        st->last_activity_us = now;
        st->last_beep_us = now;
        gtk_widget_remove_css_class(GTK_WIDGET(e), "error");
        gtk_widget_set_tooltip_text(GTK_WIDGET(e), NULL);
        if (poll) gtk_widget_set_sensitive(poll, TRUE);
    } else {
        st->inactivity_seconds = 0;
        st->current_period = 0;
        st->poll_enabled = FALSE;
        gtk_widget_add_css_class(GTK_WIDGET(e), "error");
        gtk_widget_set_tooltip_text(GTK_WIDGET(e), err ? err->message : "invalid duration");
        if (poll) {
            gtk_check_button_set_active(GTK_CHECK_BUTTON(poll), FALSE);
            gtk_widget_set_sensitive(poll, FALSE);
        }
    }
    g_clear_error(&err);
}

static void on_poll_toggled(GtkCheckButton *cb, gpointer user_data) {
    RowCtx *ctx = user_data;
    TrackerStats *st = get_or_create_stats(ctx->tv, ctx->todo_id);
    st->poll_enabled = gtk_check_button_get_active(cb);
    if (st->poll_enabled) {
        st->current_period = st->inactivity_seconds;
        st->last_beep_us = g_get_monotonic_time();
    }
}

static GtkWidget *build_todo_row(TrackerView *tv, const Todo *todo) {
    GtkWidget *row = gtk_list_box_row_new();
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_top(outer, 6);
    gtk_widget_set_margin_bottom(outer, 6);
    gtk_widget_set_margin_start(outer, 8);
    gtk_widget_set_margin_end(outer, 8);

    /* Row 1: name | K count | C count */
    GtkWidget *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *name = gtk_label_new(todo->title ? todo->title : "");
    gtk_label_set_xalign(GTK_LABEL(name), 0.0);
    gtk_label_set_wrap(GTK_LABEL(name), TRUE);
    gtk_widget_set_hexpand(name, TRUE);

    GtkWidget *k_lbl = gtk_label_new("K: 0");
    gtk_widget_add_css_class(k_lbl, "monospace");
    GtkWidget *sep   = gtk_label_new("|");
    gtk_widget_add_css_class(sep, "dim-label");
    GtkWidget *c_lbl = gtk_label_new("C: 0");
    gtk_widget_add_css_class(c_lbl, "monospace");

    gtk_box_append(GTK_BOX(r1), name);
    gtk_box_append(GTK_BOX(r1), k_lbl);
    gtk_box_append(GTK_BOX(r1), sep);
    gtk_box_append(GTK_BOX(r1), c_lbl);

    /* Row 2: beep label + small duration entry + poll checkbox */
    GtkWidget *r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *beep_lbl = gtk_label_new("beep");
    gtk_widget_add_css_class(beep_lbl, "dim-label");

    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "1h 30m");
    gtk_editable_set_width_chars(GTK_EDITABLE(entry), 10);
    gtk_widget_set_hexpand(entry, FALSE);

    GtkWidget *poll = gtk_check_button_new_with_label("poll");
    gtk_widget_set_tooltip_text(poll,
        "When checked, halve the beep period after each idle period without a key (min 1s).");
    gtk_widget_set_sensitive(poll, FALSE);

    gtk_box_append(GTK_BOX(r2), beep_lbl);
    gtk_box_append(GTK_BOX(r2), entry);
    gtk_box_append(GTK_BOX(r2), poll);

    g_object_set_data(G_OBJECT(entry), "poll-check", poll);

    gtk_box_append(GTK_BOX(outer), r1);
    gtk_box_append(GTK_BOX(outer), r2);
    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), outer);

    RowCtx *ctx = g_new0(RowCtx, 1);
    ctx->tv = tv;
    ctx->todo_id = todo->id;
    g_object_set_data_full(G_OBJECT(row), "row-ctx", ctx, g_free);
    g_object_set_data(G_OBJECT(row), "k-label", k_lbl);
    g_object_set_data(G_OBJECT(row), "c-label", c_lbl);

    g_signal_connect(entry, "changed", G_CALLBACK(on_duration_changed), ctx);
    g_signal_connect(poll, "toggled", G_CALLBACK(on_poll_toggled), ctx);

    /* Reflect existing stats. */
    TrackerStats *st = g_hash_table_lookup(tv->stats, &todo->id);
    if (st) {
        char buf[32];
        snprintf(buf, sizeof(buf), "K: %" G_GINT64_FORMAT, st->key_count);
        gtk_label_set_text(GTK_LABEL(k_lbl), buf);
        snprintf(buf, sizeof(buf), "C: %" G_GINT64_FORMAT, st->click_count);
        gtk_label_set_text(GTK_LABEL(c_lbl), buf);
        if (st->duration_text && *st->duration_text) {
            gtk_editable_set_text(GTK_EDITABLE(entry), st->duration_text);
        }
        if (st->poll_enabled && st->inactivity_seconds > 0) {
            gtk_check_button_set_active(GTK_CHECK_BUTTON(poll), TRUE);
        }
    }

    if (todo->done) {
        gtk_widget_add_css_class(name, "dim-label");
        gtk_widget_set_sensitive(entry, FALSE);
        gtk_widget_set_sensitive(poll, FALSE);
    }

    return row;
}

void tracker_view_refresh(GtkWidget *view) {
    TrackerView *tv = g_object_get_data(G_OBJECT(view), "tracker-view");
    if (!tv) return;

    GtkWidget *child = gtk_widget_get_first_child(tv->list_box);
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_list_box_remove(GTK_LIST_BOX(tv->list_box), child);
        child = next;
    }

    GPtrArray *todos = todo_controller_list();
    GHashTable *present = g_hash_table_new(g_int64_hash, g_int64_equal);
    for (guint i = 0; i < todos->len; i++) {
        Todo *t = g_ptr_array_index(todos, i);
        g_hash_table_add(present, &t->id);
        gtk_list_box_append(GTK_LIST_BOX(tv->list_box), build_todo_row(tv, t));
    }

    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, tv->stats);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        if (!g_hash_table_contains(present, k)) {
            g_hash_table_iter_remove(&it);
        }
    }

    g_hash_table_destroy(present);
    g_ptr_array_unref(todos);
}

static void tv_destroy(gpointer data) {
    TrackerView *tv = data;
    if (tv->tick_source) g_source_remove(tv->tick_source);
    if (tv->listener) keystroke_listener_free(tv->listener);
    g_hash_table_destroy(tv->stats);
    g_free(tv);
}

GtkWidget *tracker_view_new(GtkWidget *window) {
    TrackerView *tv = g_new0(TrackerView, 1);
    tv->stats = g_hash_table_new_full(g_int64_hash, g_int64_equal, g_free, stats_free);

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

    /* Mirrored todo list — sits between Latest key and History. */
    GtkWidget *list_caption = gtk_label_new("Per-todo activity");
    gtk_label_set_xalign(GTK_LABEL(list_caption), 0.0);
    gtk_widget_add_css_class(list_caption, "dim-label");
    gtk_widget_set_margin_top(list_caption, 12);

    GtkWidget *list_scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(list_scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(list_scroll, -1, 200);

    tv->list_box = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(tv->list_box), GTK_SELECTION_NONE);
    GtkWidget *empty = gtk_label_new("No todos yet — add one in the Todos tab.");
    gtk_widget_add_css_class(empty, "dim-label");
    gtk_widget_set_margin_top(empty, 12);
    gtk_widget_set_margin_bottom(empty, 12);
    gtk_list_box_set_placeholder(GTK_LIST_BOX(tv->list_box), empty);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(list_scroll), tv->list_box);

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
    gtk_box_append(GTK_BOX(box), list_caption);
    gtk_box_append(GTK_BOX(box), list_scroll);
    gtk_box_append(GTK_BOX(box), history_caption);
    gtk_box_append(GTK_BOX(box), scroll);

    /* Try OS-level listener first (captures keys + clicks system-wide). */
    GError *err = NULL;
    tv->listener = keystroke_listener_new(on_key_event, on_click_event, tv);
    if (!keystroke_listener_start(tv->listener, &err)) {
        gtk_label_set_text(GTK_LABEL(tv->status), err->message);
        gtk_widget_set_visible(tv->status, TRUE);
        g_clear_error(&err);

        keystroke_listener_free(tv->listener);
        tv->listener = NULL;

        /* Fallback: in-window key capture only (no clicks). */
        GtkEventController *kc = gtk_event_controller_key_new();
        gtk_event_controller_set_propagation_phase(kc, GTK_PHASE_CAPTURE);
        g_signal_connect(kc, "key-pressed", G_CALLBACK(on_gtk_key_pressed), tv);
        gtk_widget_add_controller(window, kc);
    }

    tv->tick_source = g_timeout_add_seconds(1, on_tick, tv);
    g_object_set_data_full(G_OBJECT(box), "tracker-view", tv, tv_destroy);

    tracker_view_refresh(box);
    return box;
}
