/* bt-preferences-dialog.h
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <adwaita.h>

G_BEGIN_DECLS

#define BT_TYPE_PREFERENCES_DIALOG (bt_preferences_dialog_get_type ())

G_DECLARE_FINAL_TYPE (BtPreferencesDialog, bt_preferences_dialog, BT, PREFERENCES_DIALOG, AdwPreferencesDialog)

AdwDialog *bt_preferences_dialog_new (GSettings *settings);

G_END_DECLS
