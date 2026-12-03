/* bt-preferences-dialog.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-preferences-dialog.h"

#include "bt-config.h"
#include "bt-themes.h"

struct _BtPreferencesDialog
{
  AdwPreferencesDialog parent_instance;

  GSettings      *settings;
  /* Values of the theme and monitor combo rows, same order of the rows models. */
  const char    **theme_names;
  GPtrArray      *monitor_values;

  AdwExpanderRow *custom_font_row;
  AdwActionRow   *font_row;
  AdwComboRow    *theme_row;
  AdwSwitchRow   *bright_colors_row;
  AdwSpinRow     *scrollback_row;
  AdwSwitchRow   *login_shell_row;
  AdwComboRow    *exit_action_row;
  AdwSwitchRow   *help_terminal_row;
  AdwComboRow    *dropdown_monitor_row;
  AdwEntryRow    *dropdown_shortcut_row;
};

G_DEFINE_FINAL_TYPE (BtPreferencesDialog, bt_preferences_dialog, ADW_TYPE_PREFERENCES_DIALOG)

/* Font */

static gboolean
is_monospace_font (gpointer item,
                   gpointer user_data)
{
  PangoFontFamily *family = NULL;

  if (PANGO_IS_FONT_FAMILY (item))
    family = item;
  else if (PANGO_IS_FONT_FACE (item))
    family = pango_font_face_get_family (item);

  return family && pango_font_family_is_monospace (family);
}

static void
on_font_chosen (GObject *source,
                GAsyncResult *result,
                gpointer user_data)
{
  g_autoptr (BtPreferencesDialog) self = user_data;
  g_autoptr (GError) error = NULL;
  PangoFontDescription *font_desc;
  g_autofree char *font = NULL;

  font_desc = gtk_font_dialog_choose_font_finish (GTK_FONT_DIALOG (source), result, &error);
  if (font_desc == NULL)
    {
      if (!g_error_matches (error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED))
        g_warning ("Failed to choose a font: %s", error->message);
      return;
    }

  font = pango_font_description_to_string (font_desc);
  g_settings_set_string (self->settings, BT_SETTING_FONT, font);
  pango_font_description_free (font_desc);
}

static void
on_font_row_activated (BtPreferencesDialog *self)
{
  g_autoptr (GtkFontDialog) dialog = gtk_font_dialog_new ();
  g_autoptr (GtkCustomFilter) filter = gtk_custom_filter_new (is_monospace_font, NULL, NULL);
  g_autofree char *font = g_settings_get_string (self->settings, BT_SETTING_FONT);
  PangoFontDescription *font_desc = pango_font_description_from_string (font);
  GtkRoot *root = gtk_widget_get_root (GTK_WIDGET (self));

  gtk_font_dialog_set_title (dialog, "Terminal Font");
  gtk_font_dialog_set_filter (dialog, GTK_FILTER (filter));
  gtk_font_dialog_choose_font (dialog, GTK_IS_WINDOW (root) ? GTK_WINDOW (root) : NULL, font_desc, NULL,
                               on_font_chosen, g_object_ref (self));
  pango_font_description_free (font_desc);
}

/* Theme */

static void
on_theme_selected (AdwComboRow *row,
                   GParamSpec *pspec,
                   BtPreferencesDialog *self)
{
  guint selected = adw_combo_row_get_selected (row);

  if (selected < g_strv_length ((char **) self->theme_names))
    g_settings_set_string (self->settings, BT_SETTING_THEME, self->theme_names[selected]);
}

static void
setup_theme_row (BtPreferencesDialog *self)
{
  g_autoptr (GtkStringList) model = NULL;
  g_autofree char *current = g_settings_get_string (self->settings, BT_SETTING_THEME);

  self->theme_names = bt_themes_dup_names ();
  model = gtk_string_list_new (self->theme_names);
  adw_combo_row_set_model (self->theme_row, G_LIST_MODEL (model));

  for (guint i = 0; self->theme_names[i]; i++)
    {
      if (g_strcmp0 (self->theme_names[i], current) == 0)
        adw_combo_row_set_selected (self->theme_row, i);
    }
  g_signal_connect (self->theme_row, "notify::selected", G_CALLBACK (on_theme_selected), self);
}

/* Drop down terminal */

static void
on_dropdown_monitor_selected (AdwComboRow *row,
                              GParamSpec *pspec,
                              BtPreferencesDialog *self)
{
  guint selected = adw_combo_row_get_selected (row);

  if (selected < self->monitor_values->len)
    g_settings_set_string (self->settings, BT_SETTING_DROPDOWN_MONITOR, g_ptr_array_index (self->monitor_values, selected));
}

static void
setup_dropdown_monitor_row (BtPreferencesDialog *self)
{
  g_autoptr (GtkStringList) labels = gtk_string_list_new (NULL);
  g_autofree char *current = g_settings_get_string (self->settings, BT_SETTING_DROPDOWN_MONITOR);
  GdkDisplay *display = gdk_display_get_default ();
  guint selected = 0;
  gboolean found = FALSE;

  self->monitor_values = g_ptr_array_new_with_free_func (g_free);

  gtk_string_list_append (labels, "Primary Monitor");
  g_ptr_array_add (self->monitor_values, g_strdup ("primary"));
  gtk_string_list_append (labels, "Monitor Under the Mouse Pointer");
  g_ptr_array_add (self->monitor_values, g_strdup ("pointer"));

  if (display)
    {
      GListModel *monitors = gdk_display_get_monitors (display);

      for (guint i = 0; i < g_list_model_get_n_items (monitors); i++)
        {
          g_autoptr (GdkMonitor) monitor = g_list_model_get_item (monitors, i);
          const char *connector = gdk_monitor_get_connector (monitor);
          const char *name = gdk_monitor_get_description (monitor);
          g_autofree char *label = NULL;

          if (connector == NULL)
            continue;
          if (name == NULL)
            name = gdk_monitor_get_model (monitor);

          label = name ? g_strdup_printf ("%s (%s)", name, connector) : g_strdup (connector);
          gtk_string_list_append (labels, label);
          g_ptr_array_add (self->monitor_values, g_strdup (connector));
        }
    }

  for (guint i = 0; i < self->monitor_values->len; i++)
    {
      if (g_strcmp0 (g_ptr_array_index (self->monitor_values, i), current) == 0)
        {
          selected = i;
          found = TRUE;
        }
    }

  /* Keep a monitor that isn't plugged right now selected. */
  if (!found)
    {
      g_autofree char *label = g_strdup_printf ("%s (Disconnected)", current);

      gtk_string_list_append (labels, label);
      g_ptr_array_add (self->monitor_values, g_strdup (current));
      selected = self->monitor_values->len - 1;
    }

  adw_combo_row_set_model (self->dropdown_monitor_row, G_LIST_MODEL (labels));
  adw_combo_row_set_selected (self->dropdown_monitor_row, selected);
  g_signal_connect (self->dropdown_monitor_row, "notify::selected", G_CALLBACK (on_dropdown_monitor_selected), self);
}

static void
on_dropdown_shortcut_apply (BtPreferencesDialog *self)
{
  GtkWidget *row = GTK_WIDGET (self->dropdown_shortcut_row);
  g_autofree char *accel = g_strstrip (g_strdup (gtk_editable_get_text (GTK_EDITABLE (row))));
  guint key = 0;
  GdkModifierType mods = 0;

  if (accel[0] == '\0')
    {
      const char *empty[] = { NULL };

      gtk_widget_remove_css_class (row, "error");
      g_settings_set_strv (self->settings, BT_SETTING_DROPDOWN_SHORTCUT, empty);
    }
  else if (gtk_accelerator_parse (accel, &key, &mods))
    {
      const char *shortcuts[] = { accel, NULL };

      gtk_widget_remove_css_class (row, "error");
      g_settings_set_strv (self->settings, BT_SETTING_DROPDOWN_SHORTCUT, shortcuts);
    }
  else
    {
      gtk_widget_add_css_class (row, "error");
    }
}

static void
setup_dropdown_shortcut_row (BtPreferencesDialog *self)
{
  g_auto (GStrv) shortcuts = g_settings_get_strv (self->settings, BT_SETTING_DROPDOWN_SHORTCUT);

  gtk_editable_set_text (GTK_EDITABLE (self->dropdown_shortcut_row), shortcuts[0] ? shortcuts[0] : "");
}

/* GObject */

static void
bt_preferences_dialog_dispose (GObject *object)
{
  BtPreferencesDialog *self = BT_PREFERENCES_DIALOG (object);

  gtk_widget_dispose_template (GTK_WIDGET (self), BT_TYPE_PREFERENCES_DIALOG);
  g_clear_object (&self->settings);
  g_clear_pointer (&self->theme_names, g_free);
  g_clear_pointer (&self->monitor_values, g_ptr_array_unref);

  G_OBJECT_CLASS (bt_preferences_dialog_parent_class)->dispose (object);
}

static void
bt_preferences_dialog_class_init (BtPreferencesDialogClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = bt_preferences_dialog_dispose;

  gtk_widget_class_set_template_from_resource (widget_class, BT_RESOURCE_BASE_PATH "/bt-preferences-dialog.ui");
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, custom_font_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, font_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, theme_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, bright_colors_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, scrollback_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, login_shell_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, exit_action_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, help_terminal_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, dropdown_monitor_row);
  gtk_widget_class_bind_template_child (widget_class, BtPreferencesDialog, dropdown_shortcut_row);
  gtk_widget_class_bind_template_callback (widget_class, on_font_row_activated);
  gtk_widget_class_bind_template_callback (widget_class, on_dropdown_shortcut_apply);
}

static void
bt_preferences_dialog_init (BtPreferencesDialog *self)
{
  gtk_widget_init_template (GTK_WIDGET (self));
}

AdwDialog *
bt_preferences_dialog_new (GSettings *settings)
{
  BtPreferencesDialog *self;

  g_return_val_if_fail (G_IS_SETTINGS (settings), NULL);

  self = g_object_new (BT_TYPE_PREFERENCES_DIALOG, NULL);
  self->settings = g_object_ref (settings);

  g_settings_bind (settings, BT_SETTING_CUSTOM_FONT, self->custom_font_row, "enable-expansion", G_SETTINGS_BIND_DEFAULT);
  g_settings_bind (settings, BT_SETTING_FONT, self->font_row, "subtitle", G_SETTINGS_BIND_GET);
  g_settings_bind (settings, BT_SETTING_BRIGHT_COLORS_FOR_BOLD, self->bright_colors_row, "active",
                   G_SETTINGS_BIND_DEFAULT);
  g_settings_bind (settings, BT_SETTING_SCROLLBACK_LINES, self->scrollback_row, "value", G_SETTINGS_BIND_DEFAULT);
  g_settings_bind (settings, BT_SETTING_LOGIN_SHELL, self->login_shell_row, "active", G_SETTINGS_BIND_DEFAULT);
  g_settings_bind (settings, BT_SETTING_EXIT_ACTION, self->exit_action_row, "selected", G_SETTINGS_BIND_DEFAULT);
  g_settings_bind (settings, BT_SETTING_SHOW_HELP_TERMINAL, self->help_terminal_row, "active",
                   G_SETTINGS_BIND_DEFAULT);

  setup_theme_row (self);
  setup_dropdown_monitor_row (self);
  setup_dropdown_shortcut_row (self);

  return ADW_DIALOG (self);
}
