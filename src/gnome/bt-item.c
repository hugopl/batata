/* bt-item.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-item.h"

typedef struct
{
  char    *title;
  guint    stack_size;
  guint    color;
  gboolean selected;
  gboolean maximized;
  gpointer model_data;
} BtItemPrivate;

G_DEFINE_TYPE_WITH_PRIVATE (BtItem, bt_item, GTK_TYPE_BOX)

enum {
  PROP_0,
  PROP_TITLE,
  PROP_SELECTED,
  PROP_MAXIMIZED,
  PROP_STACK_SIZE,
  PROP_COLOR,
  N_PROPS
};

enum {
  SIGNAL_CLOSE_REQUEST,
  N_SIGNALS
};

static GParamSpec *properties[N_PROPS];
static guint signals[N_SIGNALS];

static void
bt_item_finalize (GObject *object)
{
  BtItemPrivate *priv = bt_item_get_instance_private (BT_ITEM (object));

  g_free (priv->title);

  G_OBJECT_CLASS (bt_item_parent_class)->finalize (object);
}

static void
bt_item_get_property (GObject *object,
                      guint prop_id,
                      GValue *value,
                      GParamSpec *pspec)
{
  BtItem *self = BT_ITEM (object);

  switch (prop_id)
    {
    case PROP_TITLE:
      g_value_set_string (value, bt_item_get_title (self));
      break;
    case PROP_SELECTED:
      g_value_set_boolean (value, bt_item_get_selected (self));
      break;
    case PROP_MAXIMIZED:
      g_value_set_boolean (value, bt_item_get_maximized (self));
      break;
    case PROP_STACK_SIZE:
      g_value_set_uint (value, bt_item_get_stack_size (self));
      break;
    case PROP_COLOR:
      g_value_set_uint (value, bt_item_get_color (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bt_item_set_property (GObject *object,
                      guint prop_id,
                      const GValue *value,
                      GParamSpec *pspec)
{
  BtItem *self = BT_ITEM (object);

  switch (prop_id)
    {
    case PROP_TITLE:
      bt_item_set_title (self, g_value_get_string (value));
      break;
    case PROP_SELECTED:
      bt_item_set_selected (self, g_value_get_boolean (value));
      break;
    case PROP_MAXIMIZED:
      bt_item_set_maximized (self, g_value_get_boolean (value));
      break;
    case PROP_STACK_SIZE:
      bt_item_set_stack_size (self, g_value_get_uint (value));
      break;
    case PROP_COLOR:
      bt_item_set_color (self, g_value_get_uint (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bt_item_class_init (BtItemClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->finalize = bt_item_finalize;
  object_class->get_property = bt_item_get_property;
  object_class->set_property = bt_item_set_property;

  properties[PROP_TITLE] =
    g_param_spec_string ("title", NULL, NULL, "",
                         G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
  properties[PROP_SELECTED] =
    g_param_spec_boolean ("selected", NULL, NULL, FALSE,
                          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
  properties[PROP_MAXIMIZED] =
    g_param_spec_boolean ("maximized", NULL, NULL, FALSE,
                          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
  properties[PROP_STACK_SIZE] =
    g_param_spec_uint ("stack-size", NULL, NULL, 0, G_MAXUINT, 1,
                       G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
  properties[PROP_COLOR] =
    g_param_spec_uint ("color", NULL, NULL, 0, G_MAXUINT, 0,
                       G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
  g_object_class_install_properties (object_class, N_PROPS, properties);

  /**
   * BtItem::close-request:
   *
   * Emitted when the item wants to be removed from its container, e.g. its shell exited.
   */
  signals[SIGNAL_CLOSE_REQUEST] =
    g_signal_new ("close-request", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST, 0,
                  NULL, NULL, NULL, G_TYPE_NONE, 0);

  gtk_widget_class_set_css_name (widget_class, "item");
}

static void
bt_item_init (BtItem *self)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  priv->title = g_strdup ("");
  priv->stack_size = 1;
  gtk_orientable_set_orientation (GTK_ORIENTABLE (self), GTK_ORIENTATION_VERTICAL);
  gtk_widget_set_hexpand (GTK_WIDGET (self), TRUE);
  gtk_widget_set_vexpand (GTK_WIDGET (self), TRUE);
  gtk_widget_add_css_class (GTK_WIDGET (self), "color0");
}

const char *
bt_item_get_title (BtItem *self)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_val_if_fail (BT_IS_ITEM (self), NULL);

  return priv->title;
}

void
bt_item_set_title (BtItem *self,
                   const char *title)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_if_fail (BT_IS_ITEM (self));

  if (g_set_str (&priv->title, title ? title : ""))
    g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_TITLE]);
}

gboolean
bt_item_get_selected (BtItem *self)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_val_if_fail (BT_IS_ITEM (self), FALSE);

  return priv->selected;
}

void
bt_item_set_selected (BtItem *self,
                      gboolean selected)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_if_fail (BT_IS_ITEM (self));

  selected = !!selected;
  if (priv->selected == selected)
    return;

  priv->selected = selected;
  if (selected)
    gtk_widget_add_css_class (GTK_WIDGET (self), "selected");
  else
    gtk_widget_remove_css_class (GTK_WIDGET (self), "selected");
  g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_SELECTED]);
}

gboolean
bt_item_get_maximized (BtItem *self)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_val_if_fail (BT_IS_ITEM (self), FALSE);

  return priv->maximized;
}

void
bt_item_set_maximized (BtItem *self,
                       gboolean maximized)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_if_fail (BT_IS_ITEM (self));

  maximized = !!maximized;
  if (priv->maximized == maximized)
    return;

  priv->maximized = maximized;
  if (maximized)
    gtk_widget_add_css_class (GTK_WIDGET (self), "maximized");
  else
    gtk_widget_remove_css_class (GTK_WIDGET (self), "maximized");
  g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_MAXIMIZED]);
}

guint
bt_item_get_stack_size (BtItem *self)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_val_if_fail (BT_IS_ITEM (self), 0);

  return priv->stack_size;
}

void
bt_item_set_stack_size (BtItem *self,
                        guint stack_size)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_if_fail (BT_IS_ITEM (self));

  if (priv->stack_size == stack_size)
    return;

  priv->stack_size = stack_size;
  g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_STACK_SIZE]);
}

guint
bt_item_get_color (BtItem *self)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_val_if_fail (BT_IS_ITEM (self), 0);

  return priv->color;
}

void
bt_item_set_color (BtItem *self,
                   guint color)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);
  char css_class[16];

  g_return_if_fail (BT_IS_ITEM (self));

  if (priv->color == color)
    return;

  g_snprintf (css_class, sizeof (css_class), "color%u", priv->color);
  gtk_widget_remove_css_class (GTK_WIDGET (self), css_class);
  priv->color = color;
  g_snprintf (css_class, sizeof (css_class), "color%u", priv->color);
  gtk_widget_add_css_class (GTK_WIDGET (self), css_class);
  g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_COLOR]);
}

void
bt_item_request_close (BtItem *self)
{
  g_return_if_fail (BT_IS_ITEM (self));

  g_signal_emit (self, signals[SIGNAL_CLOSE_REQUEST], 0);
}

gpointer
bt_item_get_model_data (BtItem *self)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_val_if_fail (BT_IS_ITEM (self), NULL);

  return priv->model_data;
}

void
bt_item_set_model_data (BtItem *self,
                        gpointer data)
{
  BtItemPrivate *priv = bt_item_get_instance_private (self);

  g_return_if_fail (BT_IS_ITEM (self));

  priv->model_data = data;
}
