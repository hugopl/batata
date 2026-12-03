/* bt-application.h
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <adwaita.h>

G_BEGIN_DECLS

#define BT_TYPE_APPLICATION (bt_application_get_type ())

G_DECLARE_FINAL_TYPE (BtApplication, bt_application, BT, APPLICATION, AdwApplication)

/* The drop down terminal runs with a different application ID, so the GNOME Shell extension can identify it. */
BtApplication *bt_application_new (gboolean dropdown);

G_END_DECLS
