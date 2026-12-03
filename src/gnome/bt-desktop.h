/* bt-desktop.h - Widget tiling BtItems, the view of a BtTiling model.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <gtk/gtk.h>

#include "bt-geometry.h"
#include "bt-item.h"

G_BEGIN_DECLS

#define BT_TYPE_DESKTOP (bt_desktop_get_type ())

/* BtDesktop also implements GListModel, listing its items in most recently used order. */
G_DECLARE_FINAL_TYPE (BtDesktop, bt_desktop, BT, DESKTOP, GtkWidget)

GtkWidget *bt_desktop_new              (void);
/* Adds @item on top of the current stack. */
void       bt_desktop_add_item         (BtDesktop *self, BtItem *item);
void       bt_desktop_remove_item      (BtDesktop *self, BtItem *item);
BtItem    *bt_desktop_get_current_item (BtDesktop *self);
gboolean   bt_desktop_focus            (BtDesktop *self, BtDirection direction);
gboolean   bt_desktop_move             (BtDesktop *self, BtDirection direction);
gboolean   bt_desktop_get_maximized    (BtDesktop *self);
void       bt_desktop_set_maximized    (BtDesktop *self, gboolean maximized);
/* Logs the tiling tree, for debugging. */
void       bt_desktop_dump             (BtDesktop *self);

G_END_DECLS
