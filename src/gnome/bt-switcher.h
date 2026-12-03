/* bt-switcher.h - Popup listing the items while cycling them with Ctrl+Tab.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <adwaita.h>

G_BEGIN_DECLS

#define BT_TYPE_SWITCHER (bt_switcher_get_type ())

G_DECLARE_FINAL_TYPE (BtSwitcher, bt_switcher, BT, SWITCHER, AdwBin)

/* @model is a list of BtItem. */
GtkWidget *bt_switcher_new    (GListModel *model);
/* Shows the switcher with the item at @position selected. */
void       bt_switcher_select (BtSwitcher *self, guint position);

G_END_DECLS
