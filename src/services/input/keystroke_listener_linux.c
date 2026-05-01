#include "services/input/keystroke_listener.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <libevdev/libevdev.h>
#include <linux/input.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    int              fd;
    struct libevdev *dev;
} DeviceEntry;

struct KeystrokeListener {
    KeystrokeCallback  key_cb;
    MouseClickCallback mouse_cb;
    gpointer           user_data;

    GThread      *thread;
    gint          stop_flag;
    int           wake_pipe[2];
    GMainContext *main_ctx;
};

typedef enum { EV_KIND_KEY, EV_KIND_MOUSE } EvKind;

typedef struct {
    KeystrokeListener *l;
    EvKind             kind;
    char              *name;
} CallbackData;

static gboolean is_keyboard_or_mouse(struct libevdev *dev) {
    if (!libevdev_has_event_type(dev, EV_KEY)) return FALSE;
    return libevdev_has_event_code(dev, EV_KEY, KEY_A) ||
           libevdev_has_event_code(dev, EV_KEY, BTN_LEFT);
}

static gboolean dispatch_cb(gpointer data) {
    CallbackData *d = data;
    if (!g_atomic_int_get(&d->l->stop_flag)) {
        if (d->kind == EV_KIND_KEY && d->l->key_cb) {
            d->l->key_cb(d->name, d->l->user_data);
        } else if (d->kind == EV_KIND_MOUSE && d->l->mouse_cb) {
            d->l->mouse_cb(d->name, d->l->user_data);
        }
    }
    g_free(d->name);
    g_free(d);
    return G_SOURCE_REMOVE;
}

static void post_event(KeystrokeListener *l, EvKind kind, const char *name) {
    CallbackData *d = g_new0(CallbackData, 1);
    d->l = l;
    d->kind = kind;
    d->name = g_strdup(name);

    GSource *src = g_idle_source_new();
    g_source_set_callback(src, dispatch_cb, d, NULL);
    g_source_attach(src, l->main_ctx);
    g_source_unref(src);
}

static gboolean open_devices(GArray *devices, GError **error) {
    DIR *dir = opendir("/dev/input");
    if (!dir) {
        g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(errno),
                    "Cannot open /dev/input: %s", g_strerror(errno));
        return FALSE;
    }
    int permission_denied = 0;
    struct dirent *e;
    while ((e = readdir(dir)) != NULL) {
        if (strncmp(e->d_name, "event", 5) != 0) continue;

        char path[300];
        snprintf(path, sizeof(path), "/dev/input/%s", e->d_name);

        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0) {
            if (errno == EACCES) permission_denied = 1;
            continue;
        }

        struct libevdev *dev = NULL;
        if (libevdev_new_from_fd(fd, &dev) < 0) {
            close(fd);
            continue;
        }

        if (is_keyboard_or_mouse(dev)) {
            DeviceEntry ent = { .fd = fd, .dev = dev };
            g_array_append_val(devices, ent);
        } else {
            libevdev_free(dev);
            close(fd);
        }
    }
    closedir(dir);

    if (devices->len == 0) {
        if (permission_denied) {
            g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_ACCES,
                        "No access to /dev/input event devices. "
                        "Run: sudo usermod -aG input $USER, then log out and back in.");
        } else {
            g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_NOENT,
                        "No keyboard or mouse devices found in /dev/input.");
        }
        return FALSE;
    }
    return TRUE;
}

static void close_devices(GArray *devices) {
    for (guint i = 0; i < devices->len; i++) {
        DeviceEntry *de = &g_array_index(devices, DeviceEntry, i);
        libevdev_free(de->dev);
        close(de->fd);
    }
    g_array_free(devices, TRUE);
}

static gpointer thread_func(gpointer data) {
    KeystrokeListener *l = data;

    GError *err = NULL;
    GArray *devices = g_array_new(FALSE, FALSE, sizeof(DeviceEntry));
    if (!open_devices(devices, &err)) {
        g_warning("keystroke listener: %s", err->message);
        g_clear_error(&err);
        g_array_free(devices, TRUE);
        return NULL;
    }

    guint nfd = devices->len + 1;
    struct pollfd *pfds = g_new0(struct pollfd, nfd);
    for (guint i = 0; i < devices->len; i++) {
        pfds[i].fd = g_array_index(devices, DeviceEntry, i).fd;
        pfds[i].events = POLLIN;
    }
    pfds[devices->len].fd = l->wake_pipe[0];
    pfds[devices->len].events = POLLIN;

    while (!g_atomic_int_get(&l->stop_flag)) {
        int rc = poll(pfds, nfd, -1);
        if (rc < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (pfds[devices->len].revents & POLLIN) break;

        for (guint i = 0; i < devices->len; i++) {
            if (!(pfds[i].revents & POLLIN)) continue;
            DeviceEntry *de = &g_array_index(devices, DeviceEntry, i);

            struct input_event ev;
            int read_rc;
            do {
                read_rc = libevdev_next_event(de->dev,
                                              LIBEVDEV_READ_FLAG_NORMAL, &ev);
                if (read_rc != LIBEVDEV_READ_STATUS_SUCCESS) break;
                if (ev.type != EV_KEY || ev.value != 1) continue;

                const char *name = libevdev_event_code_get_name(EV_KEY, ev.code);
                if (!name) continue;

                if (strncmp(name, "BTN_", 4) == 0) {
                    post_event(l, EV_KIND_MOUSE, name + 4);
                } else if (strncmp(name, "KEY_", 4) == 0) {
                    post_event(l, EV_KIND_KEY, name + 4);
                }
            } while (read_rc == LIBEVDEV_READ_STATUS_SUCCESS);
        }
    }

    g_free(pfds);
    close_devices(devices);
    return NULL;
}

KeystrokeListener *keystroke_listener_new(KeystrokeCallback  key_cb,
                                          MouseClickCallback mouse_cb,
                                          gpointer           user_data) {
    KeystrokeListener *l = g_new0(KeystrokeListener, 1);
    l->key_cb = key_cb;
    l->mouse_cb = mouse_cb;
    l->user_data = user_data;
    l->wake_pipe[0] = -1;
    l->wake_pipe[1] = -1;
    l->main_ctx = g_main_context_ref_thread_default();
    return l;
}

gboolean keystroke_listener_start(KeystrokeListener *l, GError **error) {
    if (l->thread) return TRUE;
    if (pipe(l->wake_pipe) < 0) {
        g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(errno),
                    "pipe: %s", g_strerror(errno));
        return FALSE;
    }
    g_atomic_int_set(&l->stop_flag, 0);
    l->thread = g_thread_new("clock-c-input", thread_func, l);
    return TRUE;
}

void keystroke_listener_stop(KeystrokeListener *l) {
    if (!l->thread) return;

    g_atomic_int_set(&l->stop_flag, 1);
    if (l->wake_pipe[1] >= 0) {
        char b = 1;
        ssize_t n = write(l->wake_pipe[1], &b, 1);
        (void)n;
    }
    g_thread_join(l->thread);
    l->thread = NULL;

    if (l->wake_pipe[0] >= 0) close(l->wake_pipe[0]);
    if (l->wake_pipe[1] >= 0) close(l->wake_pipe[1]);
    l->wake_pipe[0] = l->wake_pipe[1] = -1;

    while (g_main_context_pending(l->main_ctx)) {
        g_main_context_iteration(l->main_ctx, FALSE);
    }
}

void keystroke_listener_free(KeystrokeListener *l) {
    if (!l) return;
    keystroke_listener_stop(l);
    if (l->main_ctx) g_main_context_unref(l->main_ctx);
    g_free(l);
}
