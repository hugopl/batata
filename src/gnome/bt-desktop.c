/* bt-desktop.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-desktop.h"

#include <adwaita.h>
#include <stdlib.h>

#include "bt-cycler.h"
#include "bt-switcher.h"
#include "bt-tiling.h"

#define ANIMATION_DURATION_MS 250
#define FOCUS_CONTROLLER_KEY  "bt-desktop-focus-controller"

struct _BtDesktop
{
  GtkWidget     parent_instance;

  BtTiling     *tiling;
  BtCycler      cycler;
  GtkWidget    *switcher;
  /* Number of items last reported to GListModel listeners. */
  guint         model_n_items;
  gboolean      maximized;

  AdwAnimation *animation;
  /* From 0.0 to 1.0 while animating a layout change. */
  double        animation_progress;
  /* BtItem → BtRect, positions before the layout change being animated. */
  GHashTable   *old_positions;
  int           width;
  int           height;
};

static void bt_desktop_list_model_init (GListModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE (BtDesktop, bt_desktop, GTK_TYPE_WIDGET,
                               G_IMPLEMENT_INTERFACE (G_TYPE_LIST_MODEL, bt_desktop_list_model_init))

enum {
  PROP_0,
  PROP_MAXIMIZED,
  N_PROPS
};

enum {
  SIGNAL_LAST_ITEM_REMOVED,
  N_SIGNALS
};

static GParamSpec *properties[N_PROPS];
static guint signals[N_SIGNALS];

static BtItem *
item_widget (BtTileItem *tile_item)
{
  return tile_item ? BT_ITEM (bt_tile_item_get_user_data (tile_item)) : NULL;
}

/* GListModel */

static GType
bt_desktop_get_item_type (GListModel *model)
{
  return BT_TYPE_ITEM;
}

static guint
bt_desktop_get_n_items (GListModel *model)
{
  return BT_DESKTOP (model)->model_n_items;
}

static gpointer
bt_desktop_get_item (GListModel *model,
                     guint position)
{
  BtDesktop *self = BT_DESKTOP (model);
  BtItem *item = item_widget (bt_tiling_get_nth_item (self->tiling, position));

  return item ? g_object_ref (item) : NULL;
}

static void
bt_desktop_list_model_init (GListModelInterface *iface)
{
  iface->get_item_type = bt_desktop_get_item_type;
  iface->get_n_items = bt_desktop_get_n_items;
  iface->get_item = bt_desktop_get_item;
}

static void
reset_model (BtDesktop *self)
{
  guint old_n_items = self->model_n_items;

  self->model_n_items = bt_tiling_get_n_items (self->tiling);
  g_list_model_items_changed (G_LIST_MODEL (self), 0, old_n_items, self->model_n_items);
}

/* Model → widgets */

static void
sync_item (BtTileItem *tile_item,
           gpointer user_data)
{
  BtItem *item = item_widget (tile_item);

  gtk_widget_set_visible (GTK_WIDGET (item), bt_tile_item_get_visible (tile_item));
  bt_item_set_selected (item, bt_tile_item_get_selected (tile_item));
  bt_item_set_maximized (item, bt_tile_item_get_maximized (tile_item));
  bt_item_set_stack_size (item, bt_tile_item_get_stack_size (tile_item));
  bt_item_set_color (item, bt_tile_item_get_color (tile_item));
}

static void
sync_items (BtDesktop *self)
{
  gboolean maximized = bt_tiling_get_maximized (self->tiling);

  bt_tiling_foreach_item (self->tiling, sync_item, NULL);
  if (self->maximized != maximized)
    {
      self->maximized = maximized;
      g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_MAXIMIZED]);
    }
}

/* Logs stacks showing an item that isn't the stack top. That's invisible to the model dumps, but it's exactly
 * what shows up on screen as two terminals having swapped. */
static void
check_visibility (BtDesktop *self)
{
  char *mismatch;

  if (gtk_widget_get_visible (self->switcher) || bt_tiling_get_maximized (self->tiling))
    return;

  mismatch = bt_tiling_check_visibility (self->tiling);
  if (mismatch)
    g_warning ("Visibility mismatch: %s", mismatch);
  free (mismatch);
}

static void
focus_current_item (BtDesktop *self)
{
  BtItem *item = bt_desktop_get_current_item (self);

  if (item && gtk_widget_get_mapped (GTK_WIDGET (self)))
    gtk_widget_grab_focus (GTK_WIDGET (item));
}

/* Layout changes */

static void
save_position (BtTileItem *tile_item,
               BtRect rect,
               gpointer user_data)
{
  BtDesktop *self = user_data;

  g_hash_table_insert (self->old_positions, item_widget (tile_item), g_memdup2 (&rect, sizeof (rect)));
}

static void
layout_change_begin (BtDesktop *self)
{
  if (g_log_writer_default_would_drop (G_LOG_LEVEL_DEBUG, G_LOG_DOMAIN) == FALSE)
    {
      char *list = bt_tiling_dump_list (self->tiling);

      g_debug ("Layout change from: %s", list);
      free (list);
    }

  /* Don't save positions in the middle of an animation, the animation keeps going to the new positions. */
  if (adw_animation_get_state (self->animation) == ADW_ANIMATION_PLAYING)
    return;

  g_hash_table_remove_all (self->old_positions);
  bt_tiling_allocate (self->tiling, self->width, self->height, save_position, self);
}

static void
layout_change_end (BtDesktop *self)
{
  sync_items (self);
  reset_model (self);
  focus_current_item (self);

  if (adw_animation_get_state (self->animation) != ADW_ANIMATION_PLAYING)
    {
      adw_animation_reset (self->animation);
      adw_animation_play (self->animation);
    }
  gtk_widget_queue_allocate (GTK_WIDGET (self));
}

static void
on_animation_value (double value,
                    gpointer user_data)
{
  BtDesktop *self = user_data;

  self->animation_progress = value;
  gtk_widget_queue_allocate (GTK_WIDGET (self));
}

static void
on_animation_done (BtDesktop *self)
{
  self->animation_progress = 1.0;
  bt_tiling_settle (self->tiling);
  sync_items (self);
  check_visibility (self);
  gtk_widget_queue_allocate (GTK_WIDGET (self));
}

/* Items */

static void
on_item_close_request (BtItem *item,
                       BtDesktop *self)
{
  bt_desktop_remove_item (self, item);
}

static void
on_item_focus_enter (GtkEventControllerFocus *controller,
                     BtDesktop *self)
{
  BtItem *item = BT_ITEM (gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (controller)));
  BtTileItem *tile_item = bt_item_get_model_data (item);
  BtTileItem *old_current;

  if (tile_item == NULL || gtk_widget_get_visible (self->switcher))
    return;

  old_current = bt_tiling_get_current_item (self->tiling);
  bt_tiling_set_current_stack (self->tiling, tile_item);
  if (old_current == bt_tiling_get_current_item (self->tiling))
    return;

  sync_items (self);
  reset_model (self);
  check_visibility (self);
}

/* Switcher */

static void
rotate_switcher (BtDesktop *self,
                 gboolean reverse)
{
  BtTileItem *tile_item;
  int position;

  if (!self->cycler.active)
    {
      gtk_widget_add_css_class (GTK_WIDGET (self), "switching");
      reset_model (self);
    }

  /* Undo the previous preview before showing the next one. */
  bt_tiling_settle (self->tiling);
  position = bt_cycler_rotate (&self->cycler, bt_tiling_get_n_items (self->tiling), reverse);
  if (position < 0)
    return;

  tile_item = bt_tiling_get_nth_item (self->tiling, (unsigned) position);
  bt_tiling_preview_item (self->tiling, tile_item);
  sync_items (self);
  bt_switcher_select (BT_SWITCHER (self->switcher), (guint) position);
  gtk_widget_queue_allocate (GTK_WIDGET (self));
}

static void
stop_switcher (BtDesktop *self)
{
  int position;

  gtk_widget_remove_css_class (GTK_WIDGET (self), "switching");
  gtk_widget_set_visible (self->switcher, FALSE);

  position = bt_cycler_stop (&self->cycler);
  if (position < 0)
    return;

  layout_change_begin (self);
  bt_tiling_set_current_item (self->tiling, bt_tiling_get_nth_item (self->tiling, (unsigned) position));
  bt_tiling_set_maximized (self->tiling, FALSE);
  bt_tiling_settle (self->tiling);
  layout_change_end (self);
}

static gboolean
is_switcher_key (guint keyval)
{
  return keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab || keyval == GDK_KEY_dead_grave ||
         keyval == GDK_KEY_grave;
}

static gboolean
on_key_pressed (GtkEventControllerKey *controller,
                guint keyval,
                guint keycode,
                GdkModifierType state,
                BtDesktop *self)
{
  if (bt_tiling_get_n_items (self->tiling) < 2)
    return GDK_EVENT_PROPAGATE;

  if ((state & GDK_CONTROL_MASK) && is_switcher_key (keyval))
    {
      gboolean reverse = keyval != GDK_KEY_Tab || (state & GDK_SHIFT_MASK);

      rotate_switcher (self, reverse);
      return GDK_EVENT_STOP;
    }
  return GDK_EVENT_PROPAGATE;
}

static void
on_key_released (GtkEventControllerKey *controller,
                 guint keyval,
                 guint keycode,
                 GdkModifierType state,
                 BtDesktop *self)
{
  if (self->cycler.active && (keyval == GDK_KEY_Control_L || keyval == GDK_KEY_Control_R))
    stop_switcher (self);
}

/* Actions */

static void
focus_action (GtkWidget *widget,
              const char *action_name,
              GVariant *parameter)
{
  bt_desktop_focus (BT_DESKTOP (widget), (BtDirection) g_variant_get_int32 (parameter));
}

static void
move_action (GtkWidget *widget,
             const char *action_name,
             GVariant *parameter)
{
  bt_desktop_move (BT_DESKTOP (widget), (BtDirection) g_variant_get_int32 (parameter));
}

static void
dump_tree_action (GtkWidget *widget,
                  const char *action_name,
                  GVariant *parameter)
{
  bt_desktop_dump (BT_DESKTOP (widget));
}

static void
setup_shortcuts (BtDesktop *self)
{
  static const struct {
    const char *accel;
    const char *action;
    BtDirection direction;
  } shortcuts[] = {
    { "<Alt>Up", "desktop.focus", BT_DIRECTION_TOP },
    { "<Alt>Down", "desktop.focus", BT_DIRECTION_BOTTOM },
    { "<Alt>Left", "desktop.focus", BT_DIRECTION_LEFT },
    { "<Alt>Right", "desktop.focus", BT_DIRECTION_RIGHT },
    { "<Alt><Shift>Up", "desktop.move", BT_DIRECTION_TOP },
    { "<Alt><Shift>Down", "desktop.move", BT_DIRECTION_BOTTOM },
    { "<Alt><Shift>Left", "desktop.move", BT_DIRECTION_LEFT },
    { "<Alt><Shift>Right", "desktop.move", BT_DIRECTION_RIGHT },
  };
  /* Capture phase, so these shortcuts aren't eaten by the terminal. */
  GtkEventController *controller = gtk_shortcut_controller_new ();
  GtkEventController *key_controller = gtk_event_controller_key_new ();

  gtk_event_controller_set_propagation_phase (controller, GTK_PHASE_CAPTURE);
  for (gsize i = 0; i < G_N_ELEMENTS (shortcuts); i++)
    {
      GtkShortcut *shortcut = gtk_shortcut_new (gtk_shortcut_trigger_parse_string (shortcuts[i].accel),
                                                gtk_named_action_new (shortcuts[i].action));

      gtk_shortcut_set_arguments (shortcut, g_variant_new_int32 ((gint32) shortcuts[i].direction));
      gtk_shortcut_controller_add_shortcut (GTK_SHORTCUT_CONTROLLER (controller), shortcut);
    }

  gtk_shortcut_controller_add_shortcut (GTK_SHORTCUT_CONTROLLER (controller),
                                        gtk_shortcut_new (gtk_shortcut_trigger_parse_string ("<Ctrl><Shift>X"),
                                                          gtk_named_action_new ("desktop.maximize")));
#ifdef BT_DEVELOPMENT
  gtk_shortcut_controller_add_shortcut (GTK_SHORTCUT_CONTROLLER (controller),
                                        gtk_shortcut_new (gtk_shortcut_trigger_parse_string ("F9"),
                                                          gtk_named_action_new ("desktop.dump-tree")));
#endif
  gtk_widget_add_controller (GTK_WIDGET (self), controller);

  gtk_event_controller_set_propagation_phase (key_controller, GTK_PHASE_CAPTURE);
  g_signal_connect (key_controller, "key-pressed", G_CALLBACK (on_key_pressed), self);
  g_signal_connect (key_controller, "key-released", G_CALLBACK (on_key_released), self);
  gtk_widget_add_controller (GTK_WIDGET (self), key_controller);
}

/* GtkWidget */

static void
bt_desktop_measure (GtkWidget *widget,
                    GtkOrientation orientation,
                    int for_size,
                    int *minimum,
                    int *natural,
                    int *minimum_baseline,
                    int *natural_baseline)
{
  /* Items are resized to whatever space is available. */
  *minimum = 0;
  *natural = 0;
}

static void
allocate_item (BtTileItem *tile_item,
               BtRect rect,
               gpointer user_data)
{
  BtDesktop *self = user_data;
  GtkWidget *item = GTK_WIDGET (item_widget (tile_item));
  int min;

  if (!gtk_widget_should_layout (item))
    return;

  if (self->animation_progress < 1.0)
    {
      BtRect *old_rect = g_hash_table_lookup (self->old_positions, item);

      if (old_rect)
        rect = bt_rect_interpolate (*old_rect, rect, self->animation_progress);
    }

  /* GTK requires widgets to be measured before allocated. */
  gtk_widget_measure (item, GTK_ORIENTATION_HORIZONTAL, -1, &min, NULL, NULL, NULL);
  gtk_widget_size_allocate (item, &(GtkAllocation) { rect.x, rect.y, rect.width, rect.height }, -1);
}

static void
bt_desktop_size_allocate (GtkWidget *widget,
                          int width,
                          int height,
                          int baseline)
{
  BtDesktop *self = BT_DESKTOP (widget);

  self->width = width;
  self->height = height;

  bt_tiling_allocate (self->tiling, width, height, allocate_item, self);

  if (gtk_widget_should_layout (self->switcher))
    {
      int switcher_width;
      int switcher_height;

      gtk_widget_measure (self->switcher, GTK_ORIENTATION_HORIZONTAL, -1, NULL, &switcher_width, NULL, NULL);
      gtk_widget_measure (self->switcher, GTK_ORIENTATION_VERTICAL, switcher_width, NULL, &switcher_height, NULL,
                          NULL);
      switcher_width = MIN (switcher_width, width);
      switcher_height = MIN (switcher_height, height);
      gtk_widget_size_allocate (self->switcher,
                                &(GtkAllocation) {
                                  (width - switcher_width) / 2,
                                  (height - switcher_height) / 2,
                                  switcher_width,
                                  switcher_height,
                                },
                                -1);
    }
}

typedef struct {
  GtkWidget   *desktop;
  GtkSnapshot *snapshot;
  GtkWidget   *skip;
} SnapshotData;

static void
snapshot_item (BtTileItem *tile_item,
               gpointer user_data)
{
  SnapshotData *data = user_data;
  GtkWidget *item = GTK_WIDGET (item_widget (tile_item));

  if (item != data->skip)
    gtk_widget_snapshot_child (data->desktop, item, data->snapshot);
}

static void
bt_desktop_snapshot (GtkWidget *widget,
                     GtkSnapshot *snapshot)
{
  BtDesktop *self = BT_DESKTOP (widget);
  GtkWidget *current = GTK_WIDGET (bt_desktop_get_current_item (self));
  SnapshotData data = { widget, snapshot, current };

  /* The current item is drawn last, so it's above the others while animating. */
  bt_tiling_foreach_item (self->tiling, snapshot_item, &data);
  if (current)
    gtk_widget_snapshot_child (widget, current, snapshot);
  gtk_widget_snapshot_child (widget, self->switcher, snapshot);
}

static void
bt_desktop_map (GtkWidget *widget)
{
  GTK_WIDGET_CLASS (bt_desktop_parent_class)->map (widget);

  /* Nothing could be focused before being mapped. */
  focus_current_item (BT_DESKTOP (widget));
}

static gboolean
bt_desktop_grab_focus (GtkWidget *widget)
{
  BtItem *item = bt_desktop_get_current_item (BT_DESKTOP (widget));

  if (item)
    return gtk_widget_grab_focus (GTK_WIDGET (item));
  return GTK_WIDGET_CLASS (bt_desktop_parent_class)->grab_focus (widget);
}

/* GObject */

static void
unparent_item (BtTileItem *tile_item,
               gpointer user_data)
{
  BtItem *item = item_widget (tile_item);

  g_signal_handlers_disconnect_by_data (item, user_data);
  bt_item_set_model_data (item, NULL);
  gtk_widget_unparent (GTK_WIDGET (item));
}

static void
bt_desktop_dispose (GObject *object)
{
  BtDesktop *self = BT_DESKTOP (object);

  if (self->animation)
    {
      g_signal_handlers_disconnect_by_data (self->animation, self);
      adw_animation_skip (self->animation);
      g_clear_object (&self->animation);
    }

  if (self->tiling)
    {
      bt_tiling_foreach_item (self->tiling, unparent_item, self);
      g_clear_pointer (&self->tiling, bt_tiling_free);
    }
  g_clear_pointer (&self->switcher, gtk_widget_unparent);
  g_clear_pointer (&self->old_positions, g_hash_table_unref);

  G_OBJECT_CLASS (bt_desktop_parent_class)->dispose (object);
}

static void
bt_desktop_get_property (GObject *object,
                         guint prop_id,
                         GValue *value,
                         GParamSpec *pspec)
{
  BtDesktop *self = BT_DESKTOP (object);

  switch (prop_id)
    {
    case PROP_MAXIMIZED:
      g_value_set_boolean (value, bt_desktop_get_maximized (self));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bt_desktop_set_property (GObject *object,
                         guint prop_id,
                         const GValue *value,
                         GParamSpec *pspec)
{
  BtDesktop *self = BT_DESKTOP (object);

  switch (prop_id)
    {
    case PROP_MAXIMIZED:
      bt_desktop_set_maximized (self, g_value_get_boolean (value));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bt_desktop_class_init (BtDesktopClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = bt_desktop_dispose;
  object_class->get_property = bt_desktop_get_property;
  object_class->set_property = bt_desktop_set_property;

  widget_class->measure = bt_desktop_measure;
  widget_class->size_allocate = bt_desktop_size_allocate;
  widget_class->snapshot = bt_desktop_snapshot;
  widget_class->grab_focus = bt_desktop_grab_focus;
  widget_class->map = bt_desktop_map;

  properties[PROP_MAXIMIZED] =
    g_param_spec_boolean ("maximized", NULL, NULL, FALSE,
                          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
  g_object_class_install_properties (object_class, N_PROPS, properties);

  /**
   * BtDesktop::last-item-removed:
   *
   * Emitted when the last item is removed, leaving the desktop empty.
   */
  signals[SIGNAL_LAST_ITEM_REMOVED] =
    g_signal_new ("last-item-removed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST, 0,
                  NULL, NULL, NULL, G_TYPE_NONE, 0);

  gtk_widget_class_install_action (widget_class, "desktop.focus", "i", focus_action);
  gtk_widget_class_install_action (widget_class, "desktop.move", "i", move_action);
  gtk_widget_class_install_action (widget_class, "desktop.dump-tree", NULL, dump_tree_action);
  gtk_widget_class_install_property_action (widget_class, "desktop.maximize", "maximized");

  gtk_widget_class_set_css_name (widget_class, "desktop");
}

static void
bt_desktop_init (BtDesktop *self)
{
  AdwAnimationTarget *target;

  self->tiling = bt_tiling_new ();
  self->animation_progress = 1.0;
  self->old_positions = g_hash_table_new_full (NULL, NULL, NULL, g_free);

  gtk_widget_set_hexpand (GTK_WIDGET (self), TRUE);
  gtk_widget_set_vexpand (GTK_WIDGET (self), TRUE);
  gtk_widget_set_focusable (GTK_WIDGET (self), TRUE);
  gtk_widget_set_overflow (GTK_WIDGET (self), GTK_OVERFLOW_HIDDEN);

  self->switcher = bt_switcher_new (G_LIST_MODEL (self));
  gtk_widget_set_parent (self->switcher, GTK_WIDGET (self));

  target = adw_callback_animation_target_new (on_animation_value, self, NULL);
  self->animation = adw_timed_animation_new (GTK_WIDGET (self), 0.0, 1.0, ANIMATION_DURATION_MS, target);
  g_signal_connect_swapped (self->animation, "done", G_CALLBACK (on_animation_done), self);

  setup_shortcuts (self);
}

/* Public API */

GtkWidget *
bt_desktop_new (void)
{
  return g_object_new (BT_TYPE_DESKTOP, NULL);
}

void
bt_desktop_add_item (BtDesktop *self,
                     BtItem *item)
{
  GtkEventController *focus_controller;
  BtTileItem *tile_item;

  g_return_if_fail (BT_IS_DESKTOP (self));
  g_return_if_fail (BT_IS_ITEM (item));
  g_return_if_fail (gtk_widget_get_parent (GTK_WIDGET (item)) == NULL);

  layout_change_begin (self);

  tile_item = bt_tiling_add_item (self->tiling, item);
  bt_item_set_model_data (item, tile_item);
  gtk_widget_set_parent (GTK_WIDGET (item), GTK_WIDGET (self));
  g_signal_connect (item, "close-request", G_CALLBACK (on_item_close_request), self);

  focus_controller = gtk_event_controller_focus_new ();
  g_signal_connect (focus_controller, "enter", G_CALLBACK (on_item_focus_enter), self);
  gtk_widget_add_controller (GTK_WIDGET (item), focus_controller);
  g_object_set_data (G_OBJECT (item), FOCUS_CONTROLLER_KEY, focus_controller);

  layout_change_end (self);
}

void
bt_desktop_remove_item (BtDesktop *self,
                        BtItem *item)
{
  BtTileItem *tile_item;
  GtkEventController *focus_controller;

  g_return_if_fail (BT_IS_DESKTOP (self));
  g_return_if_fail (BT_IS_ITEM (item));

  tile_item = bt_item_get_model_data (item);
  if (tile_item == NULL || gtk_widget_get_parent (GTK_WIDGET (item)) != GTK_WIDGET (self))
    return;

  if (self->cycler.active)
    {
      bt_cycler_stop (&self->cycler);
      gtk_widget_set_visible (self->switcher, FALSE);
      gtk_widget_remove_css_class (GTK_WIDGET (self), "switching");
    }

  layout_change_begin (self);

  bt_tiling_remove_item (self->tiling, tile_item);
  g_hash_table_remove (self->old_positions, item);
  g_signal_handlers_disconnect_by_data (item, self);
  focus_controller = g_object_get_data (G_OBJECT (item), FOCUS_CONTROLLER_KEY);
  if (focus_controller)
    {
      g_signal_handlers_disconnect_by_data (focus_controller, self);
      gtk_widget_remove_controller (GTK_WIDGET (item), focus_controller);
      g_object_set_data (G_OBJECT (item), FOCUS_CONTROLLER_KEY, NULL);
    }
  bt_item_set_model_data (item, NULL);
  gtk_widget_unparent (GTK_WIDGET (item));

  layout_change_end (self);

  if (bt_tiling_is_empty (self->tiling))
    g_signal_emit (self, signals[SIGNAL_LAST_ITEM_REMOVED], 0);
}

BtItem *
bt_desktop_get_current_item (BtDesktop *self)
{
  g_return_val_if_fail (BT_IS_DESKTOP (self), NULL);

  return self->tiling ? item_widget (bt_tiling_get_current_item (self->tiling)) : NULL;
}

gboolean
bt_desktop_focus (BtDesktop *self,
                  BtDirection direction)
{
  g_return_val_if_fail (BT_IS_DESKTOP (self), FALSE);

  g_debug ("Focus %s", bt_direction_to_string (direction));
  if (!bt_tiling_focus (self->tiling, direction))
    return FALSE;

  sync_items (self);
  reset_model (self);
  focus_current_item (self);
  check_visibility (self);
  return TRUE;
}

gboolean
bt_desktop_move (BtDesktop *self,
                 BtDirection direction)
{
  g_return_val_if_fail (BT_IS_DESKTOP (self), FALSE);

  g_debug ("Move %s", bt_direction_to_string (direction));
  layout_change_begin (self);
  if (!bt_tiling_move (self->tiling, direction))
    return FALSE;

  layout_change_end (self);
  return TRUE;
}

gboolean
bt_desktop_get_maximized (BtDesktop *self)
{
  g_return_val_if_fail (BT_IS_DESKTOP (self), FALSE);

  return self->maximized;
}

void
bt_desktop_set_maximized (BtDesktop *self,
                          gboolean maximized)
{
  g_return_if_fail (BT_IS_DESKTOP (self));

  layout_change_begin (self);
  if (bt_tiling_set_maximized (self->tiling, maximized))
    layout_change_end (self);
}

void
bt_desktop_dump (BtDesktop *self)
{
  char *list;
  char *tree;

  g_return_if_fail (BT_IS_DESKTOP (self));

  list = bt_tiling_dump_list (self->tiling);
  tree = bt_tiling_dump_tree (self->tiling, self->width, self->height);
  g_message ("MRU list: %s\n%s", list, tree);
  free (list);
  free (tree);
}
