/* bt-application.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-application.h"

#include <stdlib.h>
#include <unistd.h>

#include "bt-config.h"
#include "bt-log.h"
#include "bt-window.h"

struct _BtApplication
{
  AdwApplication parent_instance;

  GSettings     *settings;
  gboolean       dropdown;
};

G_DEFINE_FINAL_TYPE (BtApplication, bt_application, ADW_TYPE_APPLICATION)

static const GOptionEntry option_entries[] = {
  { "version", 0, 0, G_OPTION_ARG_NONE, NULL, "Show version information and exit", NULL },
  { "license", 0, 0, G_OPTION_ARG_NONE, NULL, "Show license information and exit", NULL },
  { "log-level", 0, 0, G_OPTION_ARG_STRING, NULL, "Log level: debug, info, message, warning or critical", "LEVEL" },
  { "dropdown", 0, 0, G_OPTION_ARG_NONE, NULL, "Run as a drop down terminal (needs the Batata GNOME Shell extension)",
    NULL },
  G_OPTION_ENTRY_NULL
};

static int
bt_application_handle_local_options (GApplication *application,
                                     GVariantDict *options)
{
  const char *log_level = NULL;

  if (g_variant_dict_contains (options, "version"))
    {
      g_print ("Batata version %s, built with GTK %d.%d.%d, libadwaita %d.%d.%d.\n", BT_VERSION,
               GTK_MAJOR_VERSION, GTK_MINOR_VERSION, GTK_MICRO_VERSION,
               ADW_MAJOR_VERSION, ADW_MINOR_VERSION, ADW_MICRO_VERSION);
      return EXIT_SUCCESS;
    }

  if (g_variant_dict_contains (options, "license"))
    {
      g_autoptr (GBytes) license = g_resources_lookup_data (BT_RESOURCE_BASE_PATH "/LICENSE",
                                                            G_RESOURCE_LOOKUP_FLAGS_NONE, NULL);

      if (license)
        g_print ("%.*s", (int) g_bytes_get_size (license), (const char *) g_bytes_get_data (license, NULL));
      return EXIT_SUCCESS;
    }

  if (g_variant_dict_lookup (options, "log-level", "&s", &log_level))
    {
      g_autoptr (GError) error = NULL;

      if (!bt_log_set_level (log_level, &error))
        {
          g_printerr ("%s\n", error->message);
          return EXIT_FAILURE;
        }
    }

  return G_APPLICATION_CLASS (bt_application_parent_class)->handle_local_options (application, options);
}

static void
bt_application_startup (GApplication *application)
{
  static const struct {
    const char *action;
    const char *accels[3];
  } accels[] = {
    { "win.new-terminal", { "<Ctrl><Shift>N", NULL } },
    { "win.new-tab", { "<Ctrl><Shift>T", NULL } },
    { "win.preferences", { "<Ctrl>comma", NULL } },
    { "win.zoom-in", { "<Ctrl>plus", "<Ctrl>equal", NULL } },
    { "win.zoom-out", { "<Ctrl>minus", NULL } },
    { "win.zoom-reset", { "<Ctrl>0", NULL } },
    { "win.fullscreen", { "F11", NULL } },
    { "window.close", { "<Ctrl><Shift>W", NULL } },
  };

  G_APPLICATION_CLASS (bt_application_parent_class)->startup (application);

  for (gsize i = 0; i < G_N_ELEMENTS (accels); i++)
    gtk_application_set_accels_for_action (GTK_APPLICATION (application), accels[i].action, accels[i].accels);

  g_info ("Batata %s started, pid: %d", BT_VERSION, (int) getpid ());
}

static void
bt_application_activate (GApplication *application)
{
  BtApplication *self = BT_APPLICATION (application);
  GtkWindow *window = NULL;

  /* There's only one drop down terminal window, the GNOME Shell extension toggles its visibility. */
  if (self->dropdown)
    window = gtk_application_get_active_window (GTK_APPLICATION (application));

  if (window == NULL)
    {
      if (self->settings == NULL)
        self->settings = g_settings_new (BT_APPLICATION_ID);
      window = GTK_WINDOW (bt_window_new (ADW_APPLICATION (application), self->settings, self->dropdown));
    }

  gtk_window_present (window);
}

static void
bt_application_dispose (GObject *object)
{
  BtApplication *self = BT_APPLICATION (object);

  g_clear_object (&self->settings);

  G_OBJECT_CLASS (bt_application_parent_class)->dispose (object);
}

static void
bt_application_class_init (BtApplicationClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GApplicationClass *application_class = G_APPLICATION_CLASS (klass);

  object_class->dispose = bt_application_dispose;
  application_class->handle_local_options = bt_application_handle_local_options;
  application_class->startup = bt_application_startup;
  application_class->activate = bt_application_activate;
}

static void
bt_application_init (BtApplication *self)
{
  g_application_add_main_option_entries (G_APPLICATION (self), option_entries);
}

BtApplication *
bt_application_new (gboolean dropdown)
{
  GApplicationFlags flags = G_APPLICATION_DEFAULT_FLAGS;
  BtApplication *self;

#ifdef BT_DEVELOPMENT
  flags |= G_APPLICATION_NON_UNIQUE;
#endif

  self = g_object_new (BT_TYPE_APPLICATION,
                       "application-id", dropdown ? BT_DROPDOWN_APPLICATION_ID : BT_APPLICATION_ID,
                       "flags", flags,
                       /* Resources live under the main application ID path, also in drop down mode. */
                       "resource-base-path", BT_RESOURCE_BASE_PATH,
                       NULL);
  self->dropdown = dropdown;
  return self;
}
