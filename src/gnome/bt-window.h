/* bt-window.h - Main window.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <adwaita.h>

G_BEGIN_DECLS

#define BT_TYPE_WINDOW (bt_window_get_type ())

G_DECLARE_FINAL_TYPE (BtWindow, bt_window, BT, WINDOW, AdwApplicationWindow)

/* A @dropdown window is shown as drop down terminal by the Batata GNOME Shell extension. */
BtWindow *bt_window_new (AdwApplication *application, GSettings *settings, gboolean dropdown);

G_END_DECLS
