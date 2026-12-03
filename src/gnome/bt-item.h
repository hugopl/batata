/* bt-item.h - Base class for widgets tiled by BtDesktop.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define BT_TYPE_ITEM (bt_item_get_type ())

G_DECLARE_DERIVABLE_TYPE (BtItem, bt_item, BT, ITEM, GtkBox)

struct _BtItemClass
{
  GtkBoxClass parent_class;
};

const char *bt_item_get_title      (BtItem *self);
void        bt_item_set_title      (BtItem *self, const char *title);
gboolean    bt_item_get_selected   (BtItem *self);
void        bt_item_set_selected   (BtItem *self, gboolean selected);
gboolean    bt_item_get_maximized  (BtItem *self);
void        bt_item_set_maximized  (BtItem *self, gboolean maximized);
guint       bt_item_get_stack_size (BtItem *self);
void        bt_item_set_stack_size (BtItem *self, guint stack_size);
guint       bt_item_get_color      (BtItem *self);
void        bt_item_set_color      (BtItem *self, guint color);

/* Asks the container to remove this item. */
void        bt_item_request_close  (BtItem *self);

/* Opaque data used by the container to map the widget to its model. */
gpointer    bt_item_get_model_data (BtItem *self);
void        bt_item_set_model_data (BtItem *self, gpointer data);

G_END_DECLS
