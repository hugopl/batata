/* bt-shell-extension.h - The drop down terminal needs the Batata GNOME Shell extension, this asks the user to
 * enable it when it's installed but disabled.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

void bt_shell_extension_ask_to_enable (GtkWindow *window, GSettings *settings);

G_END_DECLS
