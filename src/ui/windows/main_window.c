#include "ui/windows/main_window.h"

#include <stdbool.h>
#include <stdint.h>

#include "common.h"
#include "controllers/todo_controller.h"
#include "models/todo.h"
#include "ui/widgets/timer_view.h"
#include "ui/widgets/tracker_view.h"

typedef struct {
    GtkWidget *list_box;
    int64_t    todo_id;
} RowContext;

typedef struct {
    GtkWidget *entry;
    GtkWidget *list_box;
} InputCtx;

static void refresh_list(GtkWidget *list_box);

/* Refresh the Todos list AND the mirrored Timer list (if it's been built). */
static void refresh_all(GtkWidget *list_box) {
    refresh_list(list_box);
    GtkWidget *root = GTK_WIDGET(gtk_widget_get_root(list_box));
    if (!root) return;
    GtkWidget *timer_view = g_object_get_data(G_OBJECT(root), "timer-view-widget");
    if (timer_view) timer_view_refresh(timer_view);
    GtkWidget *tracker_view = g_object_get_data(G_OBJECT(root), "tracker-view-widget");
    if (tracker_view) tracker_view_refresh(tracker_view);
}

static void on_check_toggled(GtkCheckButton *check, gpointer user_data) {
    RowContext *ctx = user_data;
    todo_controller_set_done(ctx->todo_id, gtk_check_button_get_active(check));
    refresh_all(ctx->list_box);
}

static void on_delete_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    RowContext *ctx = user_data;
    todo_controller_remove(ctx->todo_id);
    refresh_all(ctx->list_box);
}

static GtkWidget *build_row(GtkWidget *list_box, const Todo *todo) {
    GtkWidget *row = gtk_list_box_row_new();
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(box, 6);
    gtk_widget_set_margin_bottom(box, 6);
    gtk_widget_set_margin_start(box, 8);
    gtk_widget_set_margin_end(box, 8);

    GtkWidget *check = gtk_check_button_new();
    gtk_check_button_set_active(GTK_CHECK_BUTTON(check), todo->done);

    GtkWidget *label = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0);
    gtk_label_set_wrap(GTK_LABEL(label), TRUE);
    gtk_widget_set_hexpand(label, TRUE);
    if (todo->done) {
        char *markup = g_markup_printf_escaped(
            "<span strikethrough=\"true\" alpha=\"60%%\">%s</span>",
            todo->title ? todo->title : "");
        gtk_label_set_markup(GTK_LABEL(label), markup);
        g_free(markup);
    } else {
        gtk_label_set_text(GTK_LABEL(label), todo->title ? todo->title : "");
    }

    GtkWidget *del = gtk_button_new_from_icon_name("edit-delete-symbolic");
    gtk_widget_add_css_class(del, "flat");
    gtk_widget_set_tooltip_text(del, "Delete");

    gtk_box_append(GTK_BOX(box), check);
    gtk_box_append(GTK_BOX(box), label);
    gtk_box_append(GTK_BOX(box), del);

    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), box);

    RowContext *ctx = g_new0(RowContext, 1);
    ctx->list_box = list_box;
    ctx->todo_id  = todo->id;
    g_object_set_data_full(G_OBJECT(row), "row-ctx", ctx, g_free);

    g_signal_connect(check, "toggled", G_CALLBACK(on_check_toggled), ctx);
    g_signal_connect(del,   "clicked", G_CALLBACK(on_delete_clicked), ctx);

    return row;
}

static void refresh_list(GtkWidget *list_box) {
    GtkWidget *child = gtk_widget_get_first_child(list_box);
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_list_box_remove(GTK_LIST_BOX(list_box), child);
        child = next;
    }

    GPtrArray *todos = todo_controller_list();
    for (guint i = 0; i < todos->len; i++) {
        Todo *t = g_ptr_array_index(todos, i);
        gtk_list_box_append(GTK_LIST_BOX(list_box), build_row(list_box, t));
    }
    g_ptr_array_unref(todos);
}

static void submit_entry(InputCtx *ctx) {
    GtkEntryBuffer *buf = gtk_entry_get_buffer(GTK_ENTRY(ctx->entry));
    const char *text = gtk_entry_buffer_get_text(buf);
    if (todo_controller_add(text) > 0) {
        gtk_entry_buffer_set_text(buf, "", -1);
        refresh_all(ctx->list_box);
    }
}

static void on_add_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    submit_entry(user_data);
}

static void on_entry_activate(GtkEntry *entry, gpointer user_data) {
    (void)entry;
    submit_entry(user_data);
}

static GtkWidget *build_todo_view(GtkWidget *window) {
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_top(page, 12);
    gtk_widget_set_margin_bottom(page, 12);
    gtk_widget_set_margin_start(page, 12);
    gtk_widget_set_margin_end(page, 12);

    GtkWidget *input_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);

    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "What needs to be done?");
    gtk_widget_set_hexpand(entry, TRUE);

    GtkWidget *add_btn = gtk_button_new_with_label("Add");
    gtk_widget_add_css_class(add_btn, "suggested-action");

    gtk_box_append(GTK_BOX(input_row), entry);
    gtk_box_append(GTK_BOX(input_row), add_btn);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_widget_set_margin_top(scroll, 12);

    GtkWidget *list_box = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list_box), GTK_SELECTION_NONE);

    GtkWidget *placeholder = gtk_label_new("No todos yet — add one above.");
    gtk_widget_set_margin_top(placeholder, 24);
    gtk_widget_set_margin_bottom(placeholder, 24);
    gtk_widget_add_css_class(placeholder, "dim-label");
    gtk_list_box_set_placeholder(GTK_LIST_BOX(list_box), placeholder);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), list_box);

    gtk_box_append(GTK_BOX(page), input_row);
    gtk_box_append(GTK_BOX(page), scroll);

    InputCtx *input_ctx = g_new0(InputCtx, 1);
    input_ctx->entry    = entry;
    input_ctx->list_box = list_box;
    g_object_set_data_full(G_OBJECT(window), "input-ctx", input_ctx, g_free);

    g_signal_connect(add_btn, "clicked",  G_CALLBACK(on_add_clicked),    input_ctx);
    g_signal_connect(entry,   "activate", G_CALLBACK(on_entry_activate), input_ctx);

    refresh_list(list_box);
    return page;
}

GtkWidget *main_window_new(GtkApplication *app) {
    GtkWidget *window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window), APP_NAME);
    gtk_window_set_default_size(GTK_WINDOW(window), 520, 640);

    GtkWidget *header = gtk_header_bar_new();
    gtk_window_set_titlebar(GTK_WINDOW(window), header);

    GtkWidget *stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack),
                                  GTK_STACK_TRANSITION_TYPE_CROSSFADE);

    gtk_stack_add_titled(GTK_STACK(stack), build_todo_view(window),
                         "todos", "Todos");

    GtkWidget *timer_view = timer_view_new();
    gtk_stack_add_titled(GTK_STACK(stack), timer_view, "timer", "Timer");
    g_object_set_data(G_OBJECT(window), "timer-view-widget", timer_view);

    GtkWidget *tracker_view = tracker_view_new(window);
    gtk_stack_add_titled(GTK_STACK(stack), tracker_view, "tracker", "Tracker");
    g_object_set_data(G_OBJECT(window), "tracker-view-widget", tracker_view);

    GtkWidget *switcher = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(switcher), GTK_STACK(stack));
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), switcher);

    gtk_window_set_child(GTK_WINDOW(window), stack);
    return window;
}
