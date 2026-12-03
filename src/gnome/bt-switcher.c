/* bt-switcher.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-switcher.h"

#include "bt-item.h"

struct _BtSwitcher
{
  AdwBin              parent_instance;

  GtkSingleSelection *selection;
  GtkListView        *list_view;
};

G_DEFINE_FINAL_TYPE (BtSwitcher, bt_switcher, ADW_TYPE_BIN)

static void
setup_item (GtkSignalListItemFactory *factory,
            GtkListItem *list_item,
            gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);

  gtk_widget_set_halign (label, GTK_ALIGN_FILL);
  gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_MIDDLE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 80);
  gtk_list_item_set_child (list_item, label);
}

static gboolean
color_to_css_classes (GBinding *binding,
                      const GValue *from_value,
                      GValue *to_value,
                      gpointer user_data)
{
  char *css_classes[] = { g_strdup_printf ("color%u", g_value_get_uint (from_value)), NULL };

  g_value_set_boxed (to_value, css_classes);
  g_free (css_classes[0]);
  return TRUE;
}

/* Rows are reused while the items are the same, so bind to the item properties instead of copying them. */
static void
bind_item (GtkSignalListItemFactory *factory,
           GtkListItem *list_item,
           gpointer user_data)
{
  BtItem *item = gtk_list_item_get_item (list_item);
  GtkWidget *label = gtk_list_item_get_child (list_item);
  GBinding *title_binding;
  GBinding *color_binding;

  title_binding = g_object_bind_property (item, "title", label, "label", G_BINDING_SYNC_CREATE);
  color_binding = g_object_bind_property_full (item, "color", label, "css-classes", G_BINDING_SYNC_CREATE,
                                               color_to_css_classes, NULL, NULL, NULL);
  g_object_set_data (G_OBJECT (list_item), "title-binding", title_binding);
  g_object_set_data (G_OBJECT (list_item), "color-binding", color_binding);
}

static void
unbind_item (GtkSignalListItemFactory *factory,
             GtkListItem *list_item,
             gpointer user_data)
{
  g_binding_unbind (g_object_get_data (G_OBJECT (list_item), "title-binding"));
  g_binding_unbind (g_object_get_data (G_OBJECT (list_item), "color-binding"));
  g_object_set_data (G_OBJECT (list_item), "title-binding", NULL);
  g_object_set_data (G_OBJECT (list_item), "color-binding", NULL);
}

static void
bt_switcher_dispose (GObject *object)
{
  BtSwitcher *self = BT_SWITCHER (object);

  g_clear_object (&self->selection);

  G_OBJECT_CLASS (bt_switcher_parent_class)->dispose (object);
}

static void
bt_switcher_class_init (BtSwitcherClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = bt_switcher_dispose;

  gtk_widget_class_set_css_name (widget_class, "widget_switcher");
}

static void
bt_switcher_init (BtSwitcher *self)
{
  GtkListItemFactory *factory = gtk_signal_list_item_factory_new ();

  g_signal_connect (factory, "setup", G_CALLBACK (setup_item), NULL);
  g_signal_connect (factory, "bind", G_CALLBACK (bind_item), NULL);
  g_signal_connect (factory, "unbind", G_CALLBACK (unbind_item), NULL);

  self->selection = gtk_single_selection_new (NULL);
  gtk_single_selection_set_autoselect (self->selection, FALSE);
  gtk_single_selection_set_can_unselect (self->selection, TRUE);

  self->list_view = GTK_LIST_VIEW (gtk_list_view_new (g_object_ref (GTK_SELECTION_MODEL (self->selection)), factory));
  gtk_widget_set_can_target (GTK_WIDGET (self->list_view), FALSE);
  adw_bin_set_child (ADW_BIN (self), GTK_WIDGET (self->list_view));
  gtk_widget_set_visible (GTK_WIDGET (self), FALSE);
}

GtkWidget *
bt_switcher_new (GListModel *model)
{
  BtSwitcher *self = g_object_new (BT_TYPE_SWITCHER, NULL);

  gtk_single_selection_set_model (self->selection, model);
  return GTK_WIDGET (self);
}

void
bt_switcher_select (BtSwitcher *self,
                    guint position)
{
  g_return_if_fail (BT_IS_SWITCHER (self));

  gtk_widget_set_visible (GTK_WIDGET (self), TRUE);
  gtk_single_selection_set_selected (self->selection, position);
  gtk_list_view_scroll_to (self->list_view, position, GTK_LIST_SCROLL_NONE, NULL);
}
