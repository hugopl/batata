/* smoke-test.c - Drives the GNOME frontend widgets, needs a display (run with `make test-gnome`).
 *
 * SPDX-License-Identifier: MIT
 */
#include <adwaita.h>
#include <vte/vte.h>

#include "bt-desktop.h"
#include "bt-preferences-dialog.h"
#include "bt-tab-view.h"
#include "bt-terminal.h"
#include "bt-window.h"

#define TIMEOUT_US (10 * G_USEC_PER_SEC)

typedef gboolean (*Condition) (gpointer data);

static void
wait_for (Condition condition,
          gpointer data)
{
  gint64 deadline = g_get_monotonic_time () + TIMEOUT_US;

  while (!condition (data))
    {
      g_assert_cmpint (g_get_monotonic_time (), <, deadline);
      g_main_context_iteration (NULL, FALSE);
      g_usleep (1000);
    }
}

static gboolean
is_mapped (gpointer widget)
{
  return gtk_widget_get_mapped (widget);
}

static guint expected_n_items;

static gboolean
has_expected_n_items (gpointer desktop)
{
  return g_list_model_get_n_items (desktop) == expected_n_items;
}

static void
flush (void)
{
  while (g_main_context_iteration (NULL, FALSE))
    ;
}

/* Saves a screenshot of the X11 screen (e.g. Xvfb) with ImageMagick when BT_SCREENSHOT_DIR is set. */
static void
screenshot (GtkWidget *widget,
            const char *name)
{
  const char *dir = g_getenv ("BT_SCREENSHOT_DIR");
  g_autofree char *command = NULL;
  gint64 until;

  if (dir == NULL)
    return;

  /* Let a few frames be drawn. */
  until = g_get_monotonic_time () + G_USEC_PER_SEC / 2;
  while (g_get_monotonic_time () < until)
    {
      g_main_context_iteration (NULL, FALSE);
      g_usleep (1000);
    }

  command = g_strdup_printf ("import -window root %s/%s.png", dir, name);
  g_spawn_command_line_sync (command, NULL, NULL, NULL, NULL);
}

static BtDesktop *
find_desktop (GtkWidget *widget)
{
  for (GtkWidget *child = gtk_widget_get_first_child (widget); child; child = gtk_widget_get_next_sibling (child))
    {
      BtDesktop *desktop;

      if (BT_IS_DESKTOP (child) && gtk_widget_get_mapped (child))
        return BT_DESKTOP (child);
      desktop = find_desktop (child);
      if (desktop)
        return desktop;
    }
  return NULL;
}

static VteTerminal *
find_vte (GtkWidget *widget)
{
  for (GtkWidget *child = gtk_widget_get_first_child (widget); child; child = gtk_widget_get_next_sibling (child))
    {
      if (VTE_IS_TERMINAL (child))
        return VTE_TERMINAL (child);
    }
  return NULL;
}

static GtkEventController *
find_key_controller (GtkWidget *widget)
{
  g_autoptr (GListModel) controllers = gtk_widget_observe_controllers (widget);

  for (guint i = 0; i < g_list_model_get_n_items (controllers); i++)
    {
      g_autoptr (GtkEventController) controller = g_list_model_get_item (controllers, i);

      if (GTK_IS_EVENT_CONTROLLER_KEY (controller))
        return controller;
    }
  return NULL;
}

/* Simulates Ctrl+Tab pressed @n_tabs times, then Ctrl released. */
static void
ctrl_tab (BtDesktop *desktop,
          int n_tabs)
{
  GtkEventController *controller = find_key_controller (GTK_WIDGET (desktop));
  gboolean handled = FALSE;

  g_assert_nonnull (controller);
  for (int i = 0; i < n_tabs; i++)
    {
      g_signal_emit_by_name (controller, "key-pressed", GDK_KEY_Tab, 0, GDK_CONTROL_MASK, &handled);
      g_assert_true (handled);
    }
  flush ();
  screenshot (gtk_widget_get_ancestor (GTK_WIDGET (desktop), GTK_TYPE_WINDOW), "switcher");
  g_signal_emit_by_name (controller, "key-released", GDK_KEY_Control_L, 0, GDK_CONTROL_MASK);
  flush ();
}

static void
test_window (GSettings *settings)
{
  BtWindow *window = bt_window_new (NULL, settings, FALSE);
  BtDesktop *desktop;
  BtItem *current;
  BtItem *other;
  BtItem *third;
  VteTerminal *vte;

  gtk_window_present (GTK_WINDOW (window));
  wait_for (is_mapped, window);
  flush ();

  desktop = find_desktop (GTK_WIDGET (window));
  g_assert_nonnull (desktop);

  /* The shell terminal and the help terminal, side by side, shell on the right is current and focused. */
  g_assert_cmpuint (g_list_model_get_n_items (G_LIST_MODEL (desktop)), ==, 2);
  current = bt_desktop_get_current_item (desktop);
  g_assert_true (bt_item_get_selected (current));
  g_assert_true (gtk_widget_is_focus (GTK_WIDGET (find_vte (GTK_WIDGET (current)))));

  /* New terminal goes to the current stack. */
  gtk_widget_activate_action (GTK_WIDGET (window), "win.new-terminal", NULL);
  flush ();
  g_assert_cmpuint (g_list_model_get_n_items (G_LIST_MODEL (desktop)), ==, 3);
  current = bt_desktop_get_current_item (desktop);
  g_assert_cmpuint (bt_item_get_stack_size (current), ==, 2);

  /* Move it up, splitting the stack. */
  g_assert_true (gtk_widget_activate_action (GTK_WIDGET (desktop), "desktop.move", "i", BT_DIRECTION_TOP));
  flush ();
  g_assert_true (bt_desktop_get_current_item (desktop) == current);
  g_assert_cmpuint (bt_item_get_stack_size (current), ==, 1);

  /* Maximize and restore. */
  gtk_widget_activate_action (GTK_WIDGET (desktop), "desktop.maximize", NULL);
  flush ();
  g_assert_true (bt_desktop_get_maximized (desktop));
  g_assert_true (bt_item_get_maximized (current));
  screenshot (GTK_WIDGET (window), "maximized");
  gtk_widget_activate_action (GTK_WIDGET (desktop), "desktop.maximize", NULL);
  flush ();
  g_assert_false (bt_desktop_get_maximized (desktop));
  g_assert_false (bt_item_get_maximized (current));
  screenshot (GTK_WIDGET (window), "three-stacks");

  /* Focus changes follow the keyboard focus. */
  g_assert_true (bt_desktop_focus (desktop, BT_DIRECTION_LEFT));
  other = bt_desktop_get_current_item (desktop);
  g_assert_true (other != current);
  gtk_widget_grab_focus (GTK_WIDGET (current));
  flush ();
  g_assert_true (bt_desktop_get_current_item (desktop) == current);

  /* Ctrl+Tab switches to the previous item in MRU order, twice goes to the one before. */
  ctrl_tab (desktop, 1);
  g_assert_true (bt_desktop_get_current_item (desktop) == other);
  ctrl_tab (desktop, 1);
  g_assert_true (bt_desktop_get_current_item (desktop) == current);
  /* MRU order is current, other, third. */
  ctrl_tab (desktop, 2);
  third = bt_desktop_get_current_item (desktop);
  g_assert_true (third != current && third != other);
  /* Now third, current, other. */
  ctrl_tab (desktop, 2);
  g_assert_true (bt_desktop_get_current_item (desktop) == other);
  /* Now other, third, current. */
  ctrl_tab (desktop, 2);
  g_assert_true (bt_desktop_get_current_item (desktop) == current);

  /* Zoom actions don't explode. */
  gtk_widget_activate_action (GTK_WIDGET (window), "win.zoom-in", NULL);
  gtk_widget_activate_action (GTK_WIDGET (window), "win.zoom-reset", NULL);

  /* A shell exiting closes its terminal, even if it's not the current one. */
  vte = find_vte (GTK_WIDGET (other));
  g_assert_nonnull (vte);
  expected_n_items = 2;
  vte_terminal_feed_child (vte, "exit\n", -1);
  wait_for (has_expected_n_items, desktop);
  g_assert_true (bt_desktop_get_current_item (desktop) == current);

  /* Preferences dialog. */
  if (g_getenv ("BT_SCREENSHOT_DIR"))
    {
      AdwDialog *dialog = bt_preferences_dialog_new (settings);

      adw_dialog_present (dialog, GTK_WIDGET (window));
      flush ();
      screenshot (GTK_WIDGET (window), "preferences");
      adw_dialog_force_close (dialog);
      flush ();
    }

  /* New tab. */
  gtk_widget_activate_action (GTK_WIDGET (window), "win.new-tab", NULL);
  flush ();
  desktop = find_desktop (GTK_WIDGET (window));
  g_assert_cmpuint (g_list_model_get_n_items (G_LIST_MODEL (desktop)), ==, 1);

  gtk_window_destroy (GTK_WINDOW (window));
  flush ();
}

int
main (int argc,
      char **argv)
{
  g_autoptr (GSettings) settings = NULL;

  g_setenv ("GSETTINGS_BACKEND", "memory", TRUE);
  g_log_set_always_fatal (G_LOG_LEVEL_CRITICAL | G_LOG_LEVEL_WARNING);

  adw_init ();
  /* AdwApplication loads these automatically from the resource base path. */
  {
    g_autoptr (GtkCssProvider) css = gtk_css_provider_new ();

    gtk_css_provider_load_from_resource (css, "/io/github/hugopl/Batata/style.css");
    gtk_style_context_add_provider_for_display (gdk_display_get_default (), GTK_STYLE_PROVIDER (css),
                                                GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    gtk_icon_theme_add_resource_path (gtk_icon_theme_get_for_display (gdk_display_get_default ()),
                                      "/io/github/hugopl/Batata/icons");
  }
  g_object_set (gtk_settings_get_default (), "gtk-enable-animations", FALSE, NULL);

  settings = g_settings_new ("io.github.hugopl.Batata");
  test_window (settings);

  g_print ("ok   gnome smoke test\n");
  return 0;
}
