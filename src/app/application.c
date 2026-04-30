#include "app/application.h"

#include <gtk/gtk.h>
#include <stdio.h>

#include "common.h"
#include "services/database/db_manager.h"
#include "services/database/migrations.h"
#include "ui/windows/main_window.h"

static void on_activate(GtkApplication *app, gpointer user_data) {
    (void)user_data;
    GtkWidget *window = main_window_new(app);
    gtk_window_present(GTK_WINDOW(window));
}

static void on_shutdown(GtkApplication *app, gpointer user_data) {
    (void)app;
    (void)user_data;
    db_manager_close();
}

int application_run(int argc, char **argv) {
    if (!db_manager_open(DB_FILENAME)) {
        fprintf(stderr, "failed to open database: %s\n", DB_FILENAME);
        return 1;
    }
    if (!migrations_run()) {
        db_manager_close();
        return 1;
    }

    GtkApplication *app = gtk_application_new(APP_ID, G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
    g_signal_connect(app, "shutdown", G_CALLBACK(on_shutdown), NULL);

    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
