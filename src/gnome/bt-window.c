/* bt-window.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-window.h"

#include "bt-config.h"
#include "bt-preferences-dialog.h"
#include "bt-shell-extension.h"
#include "bt-tab-view.h"
#include "bt-terminal.h"
#include "bt-text.h"

struct _BtWindow
{
  AdwApplicationWindow parent_instance;

  GSettings *settings;
  gboolean   dropdown;

  AdwTabBar *tab_bar;
  BtTabView *tab_view_widget;
};

G_DEFINE_FINAL_TYPE (BtWindow, bt_window, ADW_TYPE_APPLICATION_WINDOW)

enum {
  PROP_0,
  PROP_SETTINGS,
  PROP_DROPDOWN,
  N_PROPS
};

static GParamSpec *properties[N_PROPS];

static BtTerminal *
spawn_terminal (BtWindow *self)
{
  BtItem *current = bt_tab_view_get_current_item (self->tab_view_widget);
  g_autofree char *directory = NULL;

  if (BT_IS_TERMINAL (current))
    directory = bt_terminal_dup_current_directory (BT_TERMINAL (current));
  return bt_terminal_new (self->settings, NULL, directory);
}

static void
on_last_item_removed_response (GObject *source,
                               GAsyncResult *result,
                               gpointer user_data)
{
  g_autoptr (BtWindow) self = user_data;
  const char *response = adw_alert_dialog_choose_finish (ADW_ALERT_DIALOG (source), result);

  if (g_strcmp0 (response, "quit") == 0)
    gtk_window_close (GTK_WINDOW (self));
  else
    bt_tab_view_add_item (self->tab_view_widget, BT_ITEM (spawn_terminal (self)));
}

static void
on_last_item_removed (BtWindow *self)
{
  AdwDialog *dialog = adw_alert_dialog_new ("Close Window?", "The last terminal of this window was closed.");

  adw_alert_dialog_add_responses (ADW_ALERT_DIALOG (dialog),
                                  "spawn", "_New Terminal",
                                  "quit", "_Close Window",
                                  NULL);
  adw_alert_dialog_set_response_appearance (ADW_ALERT_DIALOG (dialog), "quit", ADW_RESPONSE_DESTRUCTIVE);
  adw_alert_dialog_set_default_response (ADW_ALERT_DIALOG (dialog), "quit");
  adw_alert_dialog_set_close_response (ADW_ALERT_DIALOG (dialog), "spawn");
  adw_alert_dialog_choose (ADW_ALERT_DIALOG (dialog), GTK_WIDGET (self), NULL, on_last_item_removed_response,
                           g_object_ref (self));
}

/* Actions */

static void
new_terminal_action (GtkWidget *widget,
                     const char *action_name,
                     GVariant *parameter)
{
  BtWindow *self = BT_WINDOW (widget);

  bt_tab_view_add_item (self->tab_view_widget, BT_ITEM (spawn_terminal (self)));
}

static void
new_tab_action (GtkWidget *widget,
                const char *action_name,
                GVariant *parameter)
{
  BtWindow *self = BT_WINDOW (widget);

  bt_tab_view_add_tab (self->tab_view_widget, BT_ITEM (spawn_terminal (self)));
}

static void
zoom_item (BtItem *item,
           gpointer user_data)
{
  const char *action_name = user_data;

  if (!BT_IS_TERMINAL (item))
    return;

  if (g_str_equal (action_name, "win.zoom-in"))
    bt_terminal_zoom_in (BT_TERMINAL (item));
  else if (g_str_equal (action_name, "win.zoom-out"))
    bt_terminal_zoom_out (BT_TERMINAL (item));
  else
    bt_terminal_zoom_reset (BT_TERMINAL (item));
}

static void
zoom_action (GtkWidget *widget,
             const char *action_name,
             GVariant *parameter)
{
  bt_tab_view_foreach_item (BT_WINDOW (widget)->tab_view_widget, zoom_item, (gpointer) action_name);
}

static void
preferences_action (GtkWidget *widget,
                    const char *action_name,
                    GVariant *parameter)
{
  adw_dialog_present (bt_preferences_dialog_new (BT_WINDOW (widget)->settings), widget);
}

static void
about_action (GtkWidget *widget,
              const char *action_name,
              GVariant *parameter)
{
  const char *developers[] = { BT_DEVELOPER, NULL };
  g_autoptr (GDateTime) now = g_date_time_new_now_local ();
  g_autofree char *copyright = g_strdup_printf ("© 2024-%d Hugo Parente Lima", g_date_time_get_year (now));

  adw_show_about_dialog (widget,
                         "application-name", BT_APPLICATION_NAME,
                         "application-icon", BT_APPLICATION_ID,
                         "version", BT_VERSION,
                         "comments", "An opinionated tiled terminal emulator",
                         "website", BT_WEBSITE,
                         "issue-url", BT_ISSUE_URL,
                         "developer-name", "Hugo Parente Lima",
                         "developers", developers,
                         "copyright", copyright,
                         "license-type", GTK_LICENSE_MIT_X11,
                         NULL);
}

/* GObject */

static void
add_help_terminal (BtWindow *self)
{
  BtDesktop *desktop = bt_tab_view_get_current_desktop (self->tab_view_widget);

  if (desktop == NULL)
    return;

  bt_desktop_add_item (desktop, BT_ITEM (bt_terminal_new (self->settings, BT_HELP_MESSAGE, NULL)));
  bt_desktop_move (desktop, BT_DIRECTION_LEFT);
  bt_desktop_focus (desktop, BT_DIRECTION_RIGHT);
}

static void
bt_window_constructed (GObject *object)
{
  BtWindow *self = BT_WINDOW (object);

  G_OBJECT_CLASS (bt_window_parent_class)->constructed (object);

  g_assert (self->settings != NULL);

  adw_tab_bar_set_view (self->tab_bar, bt_tab_view_get_tab_view (self->tab_view_widget));
  g_signal_connect_swapped (self->tab_view_widget, "last-item-removed", G_CALLBACK (on_last_item_removed), self);

  bt_tab_view_add_item (self->tab_view_widget, BT_ITEM (spawn_terminal (self)));
  if (g_settings_get_boolean (self->settings, BT_SETTING_SHOW_HELP_TERMINAL))
    add_help_terminal (self);

  if (self->dropdown)
    {
      /* The Batata GNOME Shell extension moves it to the right monitor and handles show/hide. */
      gtk_window_fullscreen (GTK_WINDOW (self));
    }
  else
    {
      /* Batata was meant to be used maximized. */
      gtk_window_maximize (GTK_WINDOW (self));
      bt_shell_extension_ask_to_enable (GTK_WINDOW (self), self->settings);
    }
}

static void
bt_window_dispose (GObject *object)
{
  BtWindow *self = BT_WINDOW (object);

  gtk_widget_dispose_template (GTK_WIDGET (self), BT_TYPE_WINDOW);
  g_clear_object (&self->settings);

  G_OBJECT_CLASS (bt_window_parent_class)->dispose (object);
}

static void
bt_window_get_property (GObject *object,
                        guint prop_id,
                        GValue *value,
                        GParamSpec *pspec)
{
  BtWindow *self = BT_WINDOW (object);

  switch (prop_id)
    {
    case PROP_SETTINGS:
      g_value_set_object (value, self->settings);
      break;
    case PROP_DROPDOWN:
      g_value_set_boolean (value, self->dropdown);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bt_window_set_property (GObject *object,
                        guint prop_id,
                        const GValue *value,
                        GParamSpec *pspec)
{
  BtWindow *self = BT_WINDOW (object);

  switch (prop_id)
    {
    case PROP_SETTINGS:
      self->settings = g_value_dup_object (value);
      break;
    case PROP_DROPDOWN:
      self->dropdown = g_value_get_boolean (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bt_window_class_init (BtWindowClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->constructed = bt_window_constructed;
  object_class->dispose = bt_window_dispose;
  object_class->get_property = bt_window_get_property;
  object_class->set_property = bt_window_set_property;

  properties[PROP_SETTINGS] =
    g_param_spec_object ("settings", NULL, NULL, G_TYPE_SETTINGS,
                         G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS);
  properties[PROP_DROPDOWN] =
    g_param_spec_boolean ("dropdown", NULL, NULL, FALSE,
                          G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS);
  g_object_class_install_properties (object_class, N_PROPS, properties);

  g_type_ensure (BT_TYPE_TAB_VIEW);
  gtk_widget_class_set_template_from_resource (widget_class, BT_RESOURCE_BASE_PATH "/bt-window.ui");
  gtk_widget_class_bind_template_child (widget_class, BtWindow, tab_bar);
  gtk_widget_class_bind_template_child (widget_class, BtWindow, tab_view_widget);

  gtk_widget_class_install_action (widget_class, "win.new-terminal", NULL, new_terminal_action);
  gtk_widget_class_install_action (widget_class, "win.new-tab", NULL, new_tab_action);
  gtk_widget_class_install_action (widget_class, "win.zoom-in", NULL, zoom_action);
  gtk_widget_class_install_action (widget_class, "win.zoom-out", NULL, zoom_action);
  gtk_widget_class_install_action (widget_class, "win.zoom-reset", NULL, zoom_action);
  gtk_widget_class_install_action (widget_class, "win.preferences", NULL, preferences_action);
  gtk_widget_class_install_action (widget_class, "win.about", NULL, about_action);
  gtk_widget_class_install_property_action (widget_class, "win.fullscreen", "fullscreened");
}

static void
bt_window_init (BtWindow *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));
#ifdef BT_DEVELOPMENT
  gtk_widget_add_css_class (GTK_WIDGET (self), "devel");
#endif
}

BtWindow *
bt_window_new (AdwApplication *application,
               GSettings *settings,
               gboolean dropdown)
{
  return g_object_new (BT_TYPE_WINDOW,
                       "application", application,
                       "settings", settings,
                       "dropdown", dropdown,
                       NULL);
}
