/* bt-tab-view.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-tab-view.h"

struct _BtTabView
{
  AdwBin      parent_instance;

  AdwTabView *tab_view;
  guint       tab_number;
};

G_DEFINE_FINAL_TYPE (BtTabView, bt_tab_view, ADW_TYPE_BIN)

enum {
  SIGNAL_LAST_ITEM_REMOVED,
  N_SIGNALS
};

static guint signals[N_SIGNALS];

static void
on_last_item_removed_from_desktop (BtDesktop *desktop,
                                   BtTabView *self)
{
  AdwTabPage *page;

  if (adw_tab_view_get_n_pages (self->tab_view) == 1)
    {
      g_signal_emit (self, signals[SIGNAL_LAST_ITEM_REMOVED], 0);
      return;
    }

  page = adw_tab_view_get_page (self->tab_view, GTK_WIDGET (desktop));
  if (page)
    adw_tab_view_close_page (self->tab_view, page);
}

static gboolean
on_close_page (AdwTabView *tab_view,
               AdwTabPage *page,
               BtTabView *self)
{
  gboolean last_page = adw_tab_view_get_n_pages (tab_view) == 1;

  adw_tab_view_close_page_finish (tab_view, page, TRUE);
  /* Closing the last tab closes the window, like other GNOME apps. */
  if (last_page)
    {
      GtkRoot *root = gtk_widget_get_root (GTK_WIDGET (self));

      if (GTK_IS_WINDOW (root))
        gtk_window_close (GTK_WINDOW (root));
    }
  return GDK_EVENT_STOP;
}

static void
bt_tab_view_class_init (BtTabViewClass *klass)
{
  /**
   * BtTabView::last-item-removed:
   *
   * Emitted when the last item of the last tab is removed.
   */
  signals[SIGNAL_LAST_ITEM_REMOVED] =
    g_signal_new ("last-item-removed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST, 0,
                  NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void
bt_tab_view_init (BtTabView *self)
{
  self->tab_view = ADW_TAB_VIEW (adw_tab_view_new ());
  adw_tab_view_set_shortcuts (self->tab_view, ADW_TAB_VIEW_SHORTCUT_ALT_DIGITS);
  g_signal_connect (self->tab_view, "close-page", G_CALLBACK (on_close_page), self);
  adw_bin_set_child (ADW_BIN (self), GTK_WIDGET (self->tab_view));
}

GtkWidget *
bt_tab_view_new (void)
{
  return g_object_new (BT_TYPE_TAB_VIEW, NULL);
}

AdwTabView *
bt_tab_view_get_tab_view (BtTabView *self)
{
  g_return_val_if_fail (BT_IS_TAB_VIEW (self), NULL);

  return self->tab_view;
}

void
bt_tab_view_add_tab (BtTabView *self,
                     BtItem *item)
{
  GtkWidget *desktop = bt_desktop_new ();
  g_autofree char *title = NULL;
  AdwTabPage *page;

  g_return_if_fail (BT_IS_TAB_VIEW (self));

  g_signal_connect (desktop, "last-item-removed", G_CALLBACK (on_last_item_removed_from_desktop), self);
  page = adw_tab_view_append (self->tab_view, desktop);
  title = g_strdup_printf ("Tab %u", ++self->tab_number);
  adw_tab_page_set_title (page, title);
  adw_tab_view_set_selected_page (self->tab_view, page);
  bt_desktop_add_item (BT_DESKTOP (desktop), item);
}

void
bt_tab_view_add_item (BtTabView *self,
                      BtItem *item)
{
  BtDesktop *desktop;

  g_return_if_fail (BT_IS_TAB_VIEW (self));

  desktop = bt_tab_view_get_current_desktop (self);
  if (desktop)
    bt_desktop_add_item (desktop, item);
  else
    bt_tab_view_add_tab (self, item);
}

BtDesktop *
bt_tab_view_get_current_desktop (BtTabView *self)
{
  AdwTabPage *page;

  g_return_val_if_fail (BT_IS_TAB_VIEW (self), NULL);

  page = adw_tab_view_get_selected_page (self->tab_view);
  return page ? BT_DESKTOP (adw_tab_page_get_child (page)) : NULL;
}

BtItem *
bt_tab_view_get_current_item (BtTabView *self)
{
  BtDesktop *desktop = bt_tab_view_get_current_desktop (self);

  return desktop ? bt_desktop_get_current_item (desktop) : NULL;
}

void
bt_tab_view_foreach_item (BtTabView *self,
                          BtTabViewItemFunc func,
                          gpointer user_data)
{
  g_return_if_fail (BT_IS_TAB_VIEW (self));

  for (int i = 0; i < adw_tab_view_get_n_pages (self->tab_view); i++)
    {
      AdwTabPage *page = adw_tab_view_get_nth_page (self->tab_view, i);
      GListModel *items = G_LIST_MODEL (adw_tab_page_get_child (page));

      for (guint j = 0; j < g_list_model_get_n_items (items); j++)
        {
          g_autoptr (BtItem) item = g_list_model_get_item (items, j);

          func (item, user_data);
        }
    }
}
