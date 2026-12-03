/* bt-shell-extension.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-shell-extension.h"

#include <adwaita.h>

#include "bt-config.h"

#define SHELL_BUS_NAME  "org.gnome.Shell"
#define SHELL_PATH      "/org/gnome/Shell"
#define SHELL_INTERFACE "org.gnome.Shell.Extensions"
#define TIMEOUT_MS      5000

typedef struct {
  GtkWindow       *window;
  GSettings       *settings;
  GDBusConnection *connection;
} AskData;

static void
ask_data_free (AskData *data)
{
  g_clear_object (&data->window);
  g_clear_object (&data->settings);
  g_clear_object (&data->connection);
  g_free (data);
}

G_DEFINE_AUTOPTR_CLEANUP_FUNC (AskData, ask_data_free)

static void
on_enabled (GObject *source,
            GAsyncResult *result,
            gpointer user_data)
{
  g_autoptr (GError) error = NULL;
  g_autoptr (GVariant) reply = g_dbus_connection_call_finish (G_DBUS_CONNECTION (source), result, &error);
  gboolean enabled = FALSE;

  if (reply == NULL)
    {
      g_warning ("Failed to enable the %s GNOME Shell extension: %s", BT_SHELL_EXTENSION_UUID, error->message);
      return;
    }

  g_variant_get (reply, "(b)", &enabled);
  if (!enabled)
    g_warning ("GNOME Shell refused to enable the %s extension.", BT_SHELL_EXTENSION_UUID);
}

static void
on_dialog_response (GObject *source,
                    GAsyncResult *result,
                    gpointer user_data)
{
  g_autoptr (AskData) data = user_data;
  const char *response = adw_alert_dialog_choose_finish (ADW_ALERT_DIALOG (source), result);

  if (g_strcmp0 (response, "enable") == 0)
    {
      g_dbus_connection_call (data->connection, SHELL_BUS_NAME, SHELL_PATH, SHELL_INTERFACE, "EnableExtension",
                              g_variant_new ("(s)", BT_SHELL_EXTENSION_UUID), G_VARIANT_TYPE ("(b)"),
                              G_DBUS_CALL_FLAGS_NONE, TIMEOUT_MS, NULL, on_enabled, NULL);
    }
  else if (g_strcmp0 (response, "never") == 0)
    {
      g_settings_set_boolean (data->settings, BT_SETTING_ASK_TO_ENABLE_EXTENSION, FALSE);
    }
}

static void
show_dialog (AskData *data)
{
  AdwDialog *dialog = adw_alert_dialog_new ("Enable Drop Down Terminal?",
                                            "The Batata GNOME Shell extension is installed but disabled, enable it "
                                            "to show Batata as a drop down terminal using F12.");

  adw_alert_dialog_add_responses (ADW_ALERT_DIALOG (dialog),
                                  "never", "_Don’t Ask Again",
                                  "later", "_Not Now",
                                  "enable", "_Enable",
                                  NULL);
  adw_alert_dialog_set_response_appearance (ADW_ALERT_DIALOG (dialog), "enable", ADW_RESPONSE_SUGGESTED);
  adw_alert_dialog_set_default_response (ADW_ALERT_DIALOG (dialog), "enable");
  adw_alert_dialog_set_close_response (ADW_ALERT_DIALOG (dialog), "later");
  adw_alert_dialog_choose (ADW_ALERT_DIALOG (dialog), GTK_WIDGET (data->window), NULL, on_dialog_response, data);
}

static void
on_extension_info (GObject *source,
                   GAsyncResult *result,
                   gpointer user_data)
{
  g_autoptr (AskData) data = user_data;
  g_autoptr (GError) error = NULL;
  g_autoptr (GVariant) reply = g_dbus_connection_call_finish (G_DBUS_CONNECTION (source), result, &error);
  g_autoptr (GVariant) info = NULL;
  g_autoptr (GVariant) uuid = NULL;
  gboolean enabled = TRUE;

  if (reply == NULL)
    {
      /* Not running on GNOME Shell. */
      g_debug ("Can't get GNOME Shell extension info: %s", error->message);
      return;
    }

  info = g_variant_get_child_value (reply, 0);
  /* The Shell returns no uuid for unknown extensions, i.e. not installed or installed after the Shell started. */
  uuid = g_variant_lookup_value (info, "uuid", G_VARIANT_TYPE_STRING);
  if (uuid == NULL)
    return;

  if (g_variant_lookup (info, "enabled", "b", &enabled) && !enabled)
    show_dialog (g_steal_pointer (&data));
}

void
bt_shell_extension_ask_to_enable (GtkWindow *window,
                                  GSettings *settings)
{
  GtkApplication *application;
  GDBusConnection *connection;
  AskData *data;

  g_return_if_fail (GTK_IS_WINDOW (window));
  g_return_if_fail (G_IS_SETTINGS (settings));

  if (!g_settings_get_boolean (settings, BT_SETTING_ASK_TO_ENABLE_EXTENSION))
    return;

  application = gtk_window_get_application (window);
  connection = application ? g_application_get_dbus_connection (G_APPLICATION (application)) : NULL;
  if (connection == NULL)
    return;

  data = g_new0 (AskData, 1);
  data->window = g_object_ref (window);
  data->settings = g_object_ref (settings);
  data->connection = g_object_ref (connection);
  g_dbus_connection_call (connection, SHELL_BUS_NAME, SHELL_PATH, SHELL_INTERFACE, "GetExtensionInfo",
                          g_variant_new ("(s)", BT_SHELL_EXTENSION_UUID), G_VARIANT_TYPE ("(a{sv})"),
                          G_DBUS_CALL_FLAGS_NONE, TIMEOUT_MS, NULL, on_extension_info, data);
}
