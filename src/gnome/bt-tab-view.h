/* bt-tab-view.h - Tabs, each one with a BtDesktop.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <adwaita.h>

#include "bt-desktop.h"

G_BEGIN_DECLS

#define BT_TYPE_TAB_VIEW (bt_tab_view_get_type ())

G_DECLARE_FINAL_TYPE (BtTabView, bt_tab_view, BT, TAB_VIEW, AdwBin)

typedef void (*BtTabViewItemFunc) (BtItem *item, gpointer user_data);

GtkWidget  *bt_tab_view_new                 (void);
AdwTabView *bt_tab_view_get_tab_view        (BtTabView *self);
void        bt_tab_view_add_tab             (BtTabView *self, BtItem *item);
/* Adds @item to the current tab, creating one if there's none. */
void        bt_tab_view_add_item            (BtTabView *self, BtItem *item);
BtDesktop  *bt_tab_view_get_current_desktop (BtTabView *self);
BtItem     *bt_tab_view_get_current_item    (BtTabView *self);
void        bt_tab_view_foreach_item        (BtTabView *self, BtTabViewItemFunc func, gpointer user_data);

G_END_DECLS
