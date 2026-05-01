#include "ui/widgets/timer_view.h"

#include <stdint.h>
#include <stdio.h>

#include "controllers/todo_controller.h"
#include "core/session.h"
#include "models/todo.h"

typedef struct {
    gint64 accumulated_us;
    gint64 started_at_us;   /* 0 when paused */
} TimerState;

typedef struct {
    GtkWidget  *list_box;
    GHashTable *states;     /* int64_t* -> TimerState* */
    guint       tick_source;
} TimerView;

typedef struct {
    TimerView *tv;
    int64_t    todo_id;
} RowCtx;

static void format_hms(gint64 us, char *buf, size_t n) {
    int total = (int)(us / G_USEC_PER_SEC);
    int h = total / 3600;
    int m = (total / 60) % 60;
    int s = total % 60;
    snprintf(buf, n, "%02d:%02d:%02d", h, m, s);
}

static void set_button_running(GtkWidget *btn, gboolean running) {
    gtk_button_set_icon_name(
        GTK_BUTTON(btn),
        running ? "media-playback-pause-symbolic"
                : "media-playback-start-symbolic");
}

static gint64 elapsed_us(const TimerState *st) {
    if (!st) return 0;
    gint64 us = st->accumulated_us;
    if (st->started_at_us != 0) {
        us += g_get_monotonic_time() - st->started_at_us;
    }
    return us;
}

static TimerState *get_or_create_state(TimerView *tv, int64_t id) {
    TimerState *st = g_hash_table_lookup(tv->states, &id);
    if (!st) {
        st = g_new0(TimerState, 1);
        int64_t *key = g_new(int64_t, 1);
        *key = id;
        g_hash_table_insert(tv->states, key, st);
    }
    return st;
}

static void refresh_icons(TimerView *tv) {
    for (GtkWidget *row = gtk_widget_get_first_child(tv->list_box);
         row != NULL;
         row = gtk_widget_get_next_sibling(row)) {
        RowCtx    *ctx = g_object_get_data(G_OBJECT(row), "row-ctx");
        GtkWidget *btn = g_object_get_data(G_OBJECT(row), "play-btn");
        if (!ctx || !btn) continue;
        TimerState *st = g_hash_table_lookup(tv->states, &ctx->todo_id);
        set_button_running(btn, st && st->started_at_us != 0);
    }
}

static void on_play_pause(GtkButton *btn, gpointer user_data) {
    (void)btn;
    RowCtx *ctx = user_data;
    TimerState *st = get_or_create_state(ctx->tv, ctx->todo_id);

    if (st->started_at_us == 0) {
        /* Pause any other running timer first. */
        GHashTableIter it;
        gpointer k, v;
        g_hash_table_iter_init(&it, ctx->tv->states);
        while (g_hash_table_iter_next(&it, &k, &v)) {
            TimerState *other = v;
            if (other != st && other->started_at_us != 0) {
                other->accumulated_us += g_get_monotonic_time() - other->started_at_us;
                other->started_at_us = 0;
            }
        }
        st->started_at_us = g_get_monotonic_time();
        session_set_active(ctx->todo_id);
    } else {
        st->accumulated_us += g_get_monotonic_time() - st->started_at_us;
        st->started_at_us = 0;
        session_set_active(0);
    }
    refresh_icons(ctx->tv);
}

static gboolean on_tick(gpointer data) {
    TimerView *tv = data;
    char buf[32];
    for (GtkWidget *row = gtk_widget_get_first_child(tv->list_box);
         row != NULL;
         row = gtk_widget_get_next_sibling(row)) {
        RowCtx    *ctx   = g_object_get_data(G_OBJECT(row), "row-ctx");
        GtkWidget *label = g_object_get_data(G_OBJECT(row), "timer-label");
        if (!ctx || !label) continue;
        TimerState *st = g_hash_table_lookup(tv->states, &ctx->todo_id);
        format_hms(elapsed_us(st), buf, sizeof(buf));
        gtk_label_set_text(GTK_LABEL(label), buf);
    }
    return G_SOURCE_CONTINUE;
}

static GtkWidget *build_row(TimerView *tv, const Todo *todo) {
    GtkWidget *row = gtk_list_box_row_new();
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(box, 6);
    gtk_widget_set_margin_bottom(box, 6);
    gtk_widget_set_margin_start(box, 8);
    gtk_widget_set_margin_end(box, 8);

    GtkWidget *play = gtk_button_new_from_icon_name("media-playback-start-symbolic");
    gtk_widget_add_css_class(play, "flat");

    GtkWidget *title = gtk_label_new(todo->title ? todo->title : "");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0);
    gtk_widget_set_hexpand(title, TRUE);
    gtk_label_set_wrap(GTK_LABEL(title), TRUE);

    GtkWidget *time_lbl = gtk_label_new("00:00:00");
    gtk_widget_add_css_class(time_lbl, "monospace");

    gtk_box_append(GTK_BOX(box), play);
    gtk_box_append(GTK_BOX(box), title);
    gtk_box_append(GTK_BOX(box), time_lbl);

    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), box);

    RowCtx *ctx = g_new0(RowCtx, 1);
    ctx->tv = tv;
    ctx->todo_id = todo->id;
    g_object_set_data_full(G_OBJECT(row), "row-ctx", ctx, g_free);
    g_object_set_data(G_OBJECT(row), "play-btn", play);
    g_object_set_data(G_OBJECT(row), "timer-label", time_lbl);

    g_signal_connect(play, "clicked", G_CALLBACK(on_play_pause), ctx);

    /* Done todos: stop any running timer and lock the row. */
    if (todo->done) {
        TimerState *running = g_hash_table_lookup(tv->states, &todo->id);
        if (running && running->started_at_us != 0) {
            running->accumulated_us += g_get_monotonic_time() - running->started_at_us;
            running->started_at_us = 0;
            if (session_active() == todo->id) session_set_active(0);
        }
        gtk_widget_set_sensitive(play, FALSE);
        gtk_widget_add_css_class(title, "dim-label");
    }

    /* Reflect any existing state when re-rendered. */
    TimerState *st = g_hash_table_lookup(tv->states, &todo->id);
    if (st) {
        set_button_running(play, st->started_at_us != 0);
        char buf[32];
        format_hms(elapsed_us(st), buf, sizeof(buf));
        gtk_label_set_text(GTK_LABEL(time_lbl), buf);
    }
    return row;
}

void timer_view_refresh(GtkWidget *view) {
    TimerView *tv = g_object_get_data(G_OBJECT(view), "timer-view");
    if (!tv) return;

    GtkWidget *child = gtk_widget_get_first_child(tv->list_box);
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_list_box_remove(GTK_LIST_BOX(tv->list_box), child);
        child = next;
    }

    GPtrArray *todos = todo_controller_list();

    /* Track which ids are currently present so we can prune orphan states. */
    GHashTable *present = g_hash_table_new(g_int64_hash, g_int64_equal);
    for (guint i = 0; i < todos->len; i++) {
        Todo *t = g_ptr_array_index(todos, i);
        g_hash_table_add(present, &t->id);
        gtk_list_box_append(GTK_LIST_BOX(tv->list_box), build_row(tv, t));
    }

    GHashTableIter it;
    gpointer k, v;
    g_hash_table_iter_init(&it, tv->states);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        if (!g_hash_table_contains(present, k)) {
            g_hash_table_iter_remove(&it);
        }
    }

    g_hash_table_destroy(present);
    g_ptr_array_unref(todos);
}

static void tv_destroy(gpointer data) {
    TimerView *tv = data;
    if (tv->tick_source) g_source_remove(tv->tick_source);
    g_hash_table_destroy(tv->states);
    g_free(tv);
}

GtkWidget *timer_view_new(void) {
    TimerView *tv = g_new0(TimerView, 1);
    tv->states = g_hash_table_new_full(g_int64_hash, g_int64_equal, g_free, g_free);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_top(root, 12);
    gtk_widget_set_margin_bottom(root, 12);
    gtk_widget_set_margin_start(root, 12);
    gtk_widget_set_margin_end(root, 12);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);

    tv->list_box = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(tv->list_box), GTK_SELECTION_NONE);

    GtkWidget *placeholder = gtk_label_new("No todos to time — add one in the Todos tab.");
    gtk_widget_add_css_class(placeholder, "dim-label");
    gtk_widget_set_margin_top(placeholder, 24);
    gtk_widget_set_margin_bottom(placeholder, 24);
    gtk_list_box_set_placeholder(GTK_LIST_BOX(tv->list_box), placeholder);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), tv->list_box);
    gtk_box_append(GTK_BOX(root), scroll);

    tv->tick_source = g_timeout_add_seconds(1, on_tick, tv);

    g_object_set_data_full(G_OBJECT(root), "timer-view", tv, tv_destroy);

    timer_view_refresh(root);
    return root;
}
