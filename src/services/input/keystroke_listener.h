#ifndef CLOCK_C_KEYSTROKE_LISTENER_H
#define CLOCK_C_KEYSTROKE_LISTENER_H

#include <glib.h>

/* System-wide keystroke listener.
 *
 * Captures key presses regardless of which window has focus by reading
 * directly from the OS input layer. Implementations:
 *   - Linux:   evdev via libevdev (keystroke_listener_linux.c)
 *   - macOS:   CGEventTap                                  (TODO)
 *   - Windows: SetWindowsHookEx WH_KEYBOARD_LL             (TODO)
 *
 * The callback fires on the GLib thread-default main context that was
 * active when keystroke_listener_new() was called (i.e. the GTK main
 * thread when constructed from UI code). `name` is borrowed — copy it
 * to keep it.
 */

typedef struct KeystrokeListener KeystrokeListener;
typedef void (*KeystrokeCallback)(const char *name, gpointer user_data);

KeystrokeListener *keystroke_listener_new(KeystrokeCallback cb, gpointer user_data);
gboolean           keystroke_listener_start(KeystrokeListener *l, GError **error);
void               keystroke_listener_stop(KeystrokeListener *l);
void               keystroke_listener_free(KeystrokeListener *l);

#endif
