#ifndef CLOCK_C_KEYSTROKE_LISTENER_H
#define CLOCK_C_KEYSTROKE_LISTENER_H

#include <glib.h>

/* System-wide input listener.
 *
 * Captures key presses AND mouse button presses regardless of which window
 * has focus, by reading directly from the OS input layer.
 *
 * Implementations:
 *   - Linux:   evdev via libevdev (keystroke_listener_linux.c)
 *   - macOS:   CGEventTap                                  (TODO)
 *   - Windows: SetWindowsHookEx WH_KEYBOARD_LL/WH_MOUSE_LL (TODO)
 *
 * Both callbacks fire on the GLib thread-default main context that was
 * active when keystroke_listener_new() was called. `name` is borrowed —
 * copy it to keep it. Either callback may be NULL.
 */

typedef struct KeystrokeListener KeystrokeListener;
typedef void (*KeystrokeCallback) (const char *key_name,    gpointer user_data);
typedef void (*MouseClickCallback)(const char *button_name, gpointer user_data);

KeystrokeListener *keystroke_listener_new(KeystrokeCallback  key_cb,
                                          MouseClickCallback mouse_cb,
                                          gpointer           user_data);
gboolean keystroke_listener_start(KeystrokeListener *l, GError **error);
void     keystroke_listener_stop(KeystrokeListener *l);
void     keystroke_listener_free(KeystrokeListener *l);

#endif
