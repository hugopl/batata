/* bt-terminal.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-terminal.h"

#include <adwaita.h>
#include <stdlib.h>
#include <vte/vte.h>

#include "bt-config.h"
#include "bt-text.h"
#include "bt-themes.h"

#ifndef PCRE2_MULTILINE
#define PCRE2_MULTILINE 0x00000400u
#endif

struct _BtTerminal
{
  BtItem          parent_instance;

  GSettings      *settings;
  VteTerminal    *vte;
  GtkLabel       *header_label;
  GtkPopoverMenu *context_menu;
};

G_DEFINE_FINAL_TYPE (BtTerminal, bt_terminal, BT_TYPE_ITEM)

enum {
  PROP_0,
  PROP_READONLY,
  N_PROPS
};

static GParamSpec *properties[N_PROPS];

static void
apply_theme (BtTerminal *self)
{
  g_autofree char *theme_name = g_settings_get_string (self->settings, BT_SETTING_THEME);
  const BtTheme *theme = bt_themes_get_current (theme_name);
  GdkRGBA foreground;
  GdkRGBA background;
  GdkRGBA palette[BT_THEME_PALETTE_SIZE];

  if (theme == NULL)
    return;

  bt_color_to_gdk_rgba (&theme->foreground, &foreground);
  bt_color_to_gdk_rgba (&theme->background, &background);
  for (gsize i = 0; i < BT_THEME_PALETTE_SIZE; i++)
    bt_color_to_gdk_rgba (&theme->palette[i], &palette[i]);
  vte_terminal_set_colors (self->vte, &foreground, &background, palette, BT_THEME_PALETTE_SIZE);
}

static void
load_settings (BtTerminal *self)
{
  vte_terminal_set_scrollback_lines (self->vte, g_settings_get_int (self->settings, BT_SETTING_SCROLLBACK_LINES));
  vte_terminal_set_bold_is_bright (self->vte,
                                   g_settings_get_boolean (self->settings, BT_SETTING_BRIGHT_COLORS_FOR_BOLD));

  if (g_settings_get_boolean (self->settings, BT_SETTING_CUSTOM_FONT))
    {
      g_autofree char *font = g_settings_get_string (self->settings, BT_SETTING_FONT);
      PangoFontDescription *font_desc = pango_font_description_from_string (font);

      vte_terminal_set_font (self->vte, font_desc);
      pango_font_description_free (font_desc);
    }
  else
    {
      vte_terminal_set_font (self->vte, NULL);
    }

  apply_theme (self);
}

static char *
dup_current_directory_display (BtTerminal *self)
{
  g_autofree char *path = bt_terminal_dup_current_directory (self);

  if (path == NULL)
    return g_strdup ("");
  return bt_path_abbreviate_home (path, g_get_home_dir ());
}

static void
update_title (BtTerminal *self)
{
  const char *title = vte_terminal_get_termprop_string (self->vte, VTE_TERMPROP_XTERM_TITLE, NULL);
  char *dir = dup_current_directory_display (self);
  char *text = bt_format_terminal_title (title, dir);

  gtk_label_set_label (self->header_label, text);
  bt_item_set_title (BT_ITEM (self), text);
  free (text);
  free (dir);
}

static void
on_termprop_changed (VteTerminal *vte,
                     const char *name,
                     BtTerminal *self)
{
  if (g_strcmp0 (name, VTE_TERMPROP_XTERM_TITLE) == 0 || g_strcmp0 (name, VTE_TERMPROP_CURRENT_DIRECTORY_URI) == 0)
    update_title (self);
}

static void
on_spawned (VteTerminal *vte,
            GPid pid,
            GError *error,
            gpointer user_data)
{
  if (error)
    g_warning ("Failed to spawn the shell: %s", error->message);
}

static void
spawn_shell (BtTerminal *self,
             const char *working_directory)
{
  g_autofree char *shell = vte_get_user_shell ();
  g_autofree char *argv0 = NULL;
  char *argv[3];

  if (shell == NULL)
    shell = g_strdup ("/bin/sh");

  if (g_settings_get_boolean (self->settings, BT_SETTING_LOGIN_SHELL))
    argv0 = g_strconcat ("-", shell, NULL);
  else
    argv0 = g_strdup (shell);

  argv[0] = shell;
  argv[1] = argv0;
  argv[2] = NULL;

  vte_terminal_spawn_async (self->vte, VTE_PTY_DEFAULT, working_directory, argv, NULL,
                            G_SPAWN_FILE_AND_ARGV_ZERO, NULL, NULL, NULL, -1, NULL, on_spawned, NULL);
}

static void
on_child_exited (VteTerminal *vte,
                 int status,
                 BtTerminal *self)
{
  switch ((BtExitAction) g_settings_get_int (self->settings, BT_SETTING_EXIT_ACTION))
    {
    case BT_EXIT_ACTION_RESTART:
      spawn_shell (self, NULL);
      break;
    case BT_EXIT_ACTION_HOLD:
      break;
    case BT_EXIT_ACTION_CLOSE:
    default:
      bt_item_request_close (BT_ITEM (self));
      break;
    }
}

static void
on_selection_changed (VteTerminal *vte,
                      BtTerminal *self)
{
  gboolean has_selection = vte_terminal_get_has_selection (vte);

  gtk_widget_action_set_enabled (GTK_WIDGET (self), "terminal.copy", has_selection);
  gtk_widget_action_set_enabled (GTK_WIDGET (self), "terminal.copy-html", has_selection);
}

static void
on_hyperlink_hover_uri_changed (VteTerminal *vte,
                                const char *uri,
                                GdkRectangle *bbox,
                                BtTerminal *self)
{
  if (!gtk_widget_get_realized (GTK_WIDGET (vte)))
    return;

  if (uri && !g_utf8_validate (uri, -1, NULL))
    uri = "💥 Invalid UTF-8 URI 💥";
  gtk_widget_set_tooltip_text (GTK_WIDGET (vte), uri);
}

static char *
dup_uri_at (BtTerminal *self,
            double x,
            double y)
{
  char *uri = vte_terminal_check_match_at (self->vte, x, y, NULL);

  if (uri == NULL)
    uri = vte_terminal_check_hyperlink_at (self->vte, x, y);
  return uri;
}

static void
open_uri (BtTerminal *self,
          const char *uri)
{
  GtkRoot *root = gtk_widget_get_root (GTK_WIDGET (self));
  g_autoptr (GtkUriLauncher) launcher = NULL;
  g_autofree char *with_scheme = NULL;

  /* Matches like "www.example.com" have no scheme. */
  if (g_uri_peek_scheme (uri) == NULL)
    {
      with_scheme = g_strdup_printf (strchr (uri, '@') ? "mailto:%s" : "http://%s", uri);
      uri = with_scheme;
    }

  launcher = gtk_uri_launcher_new (uri);
  gtk_uri_launcher_launch (launcher, GTK_IS_WINDOW (root) ? GTK_WINDOW (root) : NULL, NULL, NULL, NULL);
}

static void
on_context_menu_pressed (GtkGestureClick *gesture,
                         int n_press,
                         double x,
                         double y,
                         BtTerminal *self)
{
  g_autofree char *uri = dup_uri_at (self, x, y);
  g_autoptr (GMenu) menu = g_menu_new ();
  g_autoptr (GMenu) section = NULL;
  graphene_point_t point;

  if (uri)
    {
      g_autoptr (GMenuItem) open_item = g_menu_item_new ("_Open Link", NULL);
      g_autoptr (GMenuItem) copy_item = g_menu_item_new ("Copy _Link", NULL);

      section = g_menu_new ();
      g_menu_item_set_action_and_target_value (open_item, "terminal.open-uri", g_variant_new_string (uri));
      g_menu_item_set_action_and_target_value (copy_item, "terminal.copy-uri", g_variant_new_string (uri));
      g_menu_append_item (section, open_item);
      g_menu_append_item (section, copy_item);
      g_menu_append_section (menu, NULL, G_MENU_MODEL (section));
      g_clear_object (&section);
    }

  section = g_menu_new ();
  g_menu_append (section, "_Copy", "terminal.copy");
  g_menu_append (section, "Copy as _HTML", "terminal.copy-html");
  g_menu_append (section, "_Paste", "terminal.paste");
  g_menu_append (section, "Select _All", "terminal.select-all");
  g_menu_append_section (menu, NULL, G_MENU_MODEL (section));
  g_clear_object (&section);

  section = g_menu_new ();
  g_menu_append (section, "_Read-Only", "terminal.readonly");
  g_menu_append_section (menu, NULL, G_MENU_MODEL (section));
  g_clear_object (&section);

  section = g_menu_new ();
  g_menu_append (section, "_Preferences", "win.preferences");
  g_menu_append (section, "_Keyboard Shortcuts", "app.shortcuts");
  g_menu_append (section, "_About Batata", "win.about");
  g_menu_append_section (menu, NULL, G_MENU_MODEL (section));

  if (!gtk_widget_compute_point (GTK_WIDGET (self->vte), GTK_WIDGET (self),
                                 &GRAPHENE_POINT_INIT ((float) x, (float) y), &point))
    point = GRAPHENE_POINT_INIT ((float) x, (float) y);

  gtk_popover_menu_set_menu_model (self->context_menu, G_MENU_MODEL (menu));
  gtk_popover_set_pointing_to (GTK_POPOVER (self->context_menu),
                               &(GdkRectangle) { (int) point.x, (int) point.y, 1, 1 });
  gtk_popover_popup (GTK_POPOVER (self->context_menu));
  gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);
}

static void
on_left_click_pressed (GtkGestureClick *gesture,
                       int n_press,
                       double x,
                       double y,
                       BtTerminal *self)
{
  GdkModifierType state = gtk_event_controller_get_current_event_state (GTK_EVENT_CONTROLLER (gesture));
  g_autofree char *uri = NULL;

  if (!(state & GDK_CONTROL_MASK))
    return;

  uri = dup_uri_at (self, x, y);
  if (uri == NULL)
    return;

  open_uri (self, uri);
  gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);
}

/* Actions */

static void
copy_action (GtkWidget *widget,
             const char *action_name,
             GVariant *parameter)
{
  vte_terminal_copy_clipboard_format (BT_TERMINAL (widget)->vte, VTE_FORMAT_TEXT);
}

static void
copy_html_action (GtkWidget *widget,
                  const char *action_name,
                  GVariant *parameter)
{
  vte_terminal_copy_clipboard_format (BT_TERMINAL (widget)->vte, VTE_FORMAT_HTML);
}

static void
paste_action (GtkWidget *widget,
              const char *action_name,
              GVariant *parameter)
{
  vte_terminal_paste_clipboard (BT_TERMINAL (widget)->vte);
}

static void
select_all_action (GtkWidget *widget,
                   const char *action_name,
                   GVariant *parameter)
{
  vte_terminal_select_all (BT_TERMINAL (widget)->vte);
}

static void
open_uri_action (GtkWidget *widget,
                 const char *action_name,
                 GVariant *parameter)
{
  open_uri (BT_TERMINAL (widget), g_variant_get_string (parameter, NULL));
}

static void
copy_uri_action (GtkWidget *widget,
                 const char *action_name,
                 GVariant *parameter)
{
  gdk_clipboard_set_text (gtk_widget_get_clipboard (widget), g_variant_get_string (parameter, NULL));
}

/* UI setup */

static GtkWidget *
create_header (BtTerminal *self)
{
  GtkWidget *header = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 3);
  GtkWidget *stack_icon = gtk_image_new_from_icon_name ("batata-stack-symbolic");
  GtkWidget *stack_size_label = gtk_label_new ("1");
  GtkWidget *maximize_icon = gtk_image_new_from_icon_name ("view-fullscreen-symbolic");

  gtk_widget_add_css_class (header, "header");
  gtk_accessible_update_property (GTK_ACCESSIBLE (stack_icon),
                                  GTK_ACCESSIBLE_PROPERTY_LABEL, "Terminals in this stack", -1);
  g_object_bind_property (self, "stack-size", stack_size_label, "label", G_BINDING_SYNC_CREATE);
  g_object_bind_property (self, "maximized", maximize_icon, "visible", G_BINDING_SYNC_CREATE);

  self->header_label = GTK_LABEL (gtk_label_new (NULL));
  gtk_widget_set_hexpand (GTK_WIDGET (self->header_label), TRUE);
  gtk_label_set_ellipsize (self->header_label, PANGO_ELLIPSIZE_START);

  gtk_box_append (GTK_BOX (header), stack_icon);
  gtk_box_append (GTK_BOX (header), stack_size_label);
  gtk_box_append (GTK_BOX (header), maximize_icon);
  gtk_box_append (GTK_BOX (header), GTK_WIDGET (self->header_label));
  return header;
}

static void
setup_url_matching (BtTerminal *self)
{
  for (gsize i = 0; i < BT_N_URL_PATTERNS; i++)
    {
      g_autoptr (GError) error = NULL;
      VteRegex *regex = vte_regex_new_for_match (BT_URL_PATTERNS[i], -1, PCRE2_MULTILINE, &error);
      int tag;

      if (regex == NULL)
        {
          g_warning ("Invalid URL pattern %s: %s", BT_URL_PATTERNS[i], error->message);
          continue;
        }

      tag = vte_terminal_match_add_regex (self->vte, regex, 0);
      vte_terminal_match_set_cursor_name (self->vte, tag, "pointer");
      vte_regex_unref (regex);
    }
}

static void
setup_controllers (BtTerminal *self)
{
  static const struct {
    const char *accel;
    const char *action;
  } shortcuts[] = {
    { "<Ctrl><Shift>c", "terminal.copy" },
    { "<Ctrl><Shift>v", "terminal.paste" },
  };
  GtkEventController *controller = gtk_shortcut_controller_new ();
  GtkGesture *gesture;

  /* Capture phase, otherwise the terminal gets the key presses first. */
  gtk_event_controller_set_propagation_phase (controller, GTK_PHASE_CAPTURE);
  for (gsize i = 0; i < G_N_ELEMENTS (shortcuts); i++)
    {
      gtk_shortcut_controller_add_shortcut (GTK_SHORTCUT_CONTROLLER (controller),
                                            gtk_shortcut_new (gtk_shortcut_trigger_parse_string (shortcuts[i].accel),
                                                              gtk_named_action_new (shortcuts[i].action)));
    }
  gtk_widget_add_controller (GTK_WIDGET (self), controller);

  gesture = gtk_gesture_click_new ();
  gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), GDK_BUTTON_SECONDARY);
  gtk_event_controller_set_propagation_phase (GTK_EVENT_CONTROLLER (gesture), GTK_PHASE_CAPTURE);
  g_signal_connect (gesture, "pressed", G_CALLBACK (on_context_menu_pressed), self);
  gtk_widget_add_controller (GTK_WIDGET (self->vte), GTK_EVENT_CONTROLLER (gesture));

  gesture = gtk_gesture_click_new ();
  gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), GDK_BUTTON_PRIMARY);
  gtk_event_controller_set_propagation_phase (GTK_EVENT_CONTROLLER (gesture), GTK_PHASE_CAPTURE);
  g_signal_connect (gesture, "pressed", G_CALLBACK (on_left_click_pressed), self);
  gtk_widget_add_controller (GTK_WIDGET (self->vte), GTK_EVENT_CONTROLLER (gesture));
}

/* GObject */

static gboolean
bt_terminal_grab_focus (GtkWidget *widget)
{
  return gtk_widget_grab_focus (GTK_WIDGET (BT_TERMINAL (widget)->vte));
}

static void
bt_terminal_dispose (GObject *object)
{
  BtTerminal *self = BT_TERMINAL (object);

  if (self->settings)
    g_signal_handlers_disconnect_by_data (self->settings, self);
  g_signal_handlers_disconnect_by_data (adw_style_manager_get_default (), self);
  if (self->context_menu)
    {
      gtk_widget_unparent (GTK_WIDGET (self->context_menu));
      self->context_menu = NULL;
    }
  g_clear_object (&self->settings);

  G_OBJECT_CLASS (bt_terminal_parent_class)->dispose (object);
}

static void
bt_terminal_get_property (GObject *object,
                          guint prop_id,
                          GValue *value,
                          GParamSpec *pspec)
{
  BtTerminal *self = BT_TERMINAL (object);

  switch (prop_id)
    {
    case PROP_READONLY:
      g_value_set_boolean (value, !vte_terminal_get_input_enabled (self->vte));
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bt_terminal_set_property (GObject *object,
                          guint prop_id,
                          const GValue *value,
                          GParamSpec *pspec)
{
  BtTerminal *self = BT_TERMINAL (object);

  switch (prop_id)
    {
    case PROP_READONLY:
      if (vte_terminal_get_input_enabled (self->vte) == g_value_get_boolean (value))
        {
          vte_terminal_set_input_enabled (self->vte, !g_value_get_boolean (value));
          g_object_notify_by_pspec (object, pspec);
        }
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
bt_terminal_class_init (BtTerminalClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  object_class->dispose = bt_terminal_dispose;
  object_class->get_property = bt_terminal_get_property;
  object_class->set_property = bt_terminal_set_property;
  widget_class->grab_focus = bt_terminal_grab_focus;

  properties[PROP_READONLY] =
    g_param_spec_boolean ("readonly", NULL, NULL, FALSE,
                          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
  g_object_class_install_properties (object_class, N_PROPS, properties);

  gtk_widget_class_install_action (widget_class, "terminal.copy", NULL, copy_action);
  gtk_widget_class_install_action (widget_class, "terminal.copy-html", NULL, copy_html_action);
  gtk_widget_class_install_action (widget_class, "terminal.paste", NULL, paste_action);
  gtk_widget_class_install_action (widget_class, "terminal.select-all", NULL, select_all_action);
  gtk_widget_class_install_action (widget_class, "terminal.open-uri", "s", open_uri_action);
  gtk_widget_class_install_action (widget_class, "terminal.copy-uri", "s", copy_uri_action);
  gtk_widget_class_install_property_action (widget_class, "terminal.readonly", "readonly");
}

static void
bt_terminal_init (BtTerminal *self)
{
  self->vte = VTE_TERMINAL (vte_terminal_new ());
  vte_terminal_set_allow_hyperlink (self->vte, TRUE);
  vte_terminal_set_audible_bell (self->vte, FALSE);
  gtk_widget_set_hexpand (GTK_WIDGET (self->vte), TRUE);
  gtk_widget_set_vexpand (GTK_WIDGET (self->vte), TRUE);

  gtk_box_append (GTK_BOX (self), create_header (self));
  gtk_box_append (GTK_BOX (self), GTK_WIDGET (self->vte));

  self->context_menu = GTK_POPOVER_MENU (gtk_popover_menu_new_from_model (NULL));
  gtk_popover_set_has_arrow (GTK_POPOVER (self->context_menu), FALSE);
  gtk_popover_set_position (GTK_POPOVER (self->context_menu), GTK_POS_BOTTOM);
  gtk_widget_set_halign (GTK_WIDGET (self->context_menu), GTK_ALIGN_START);
  gtk_widget_set_parent (GTK_WIDGET (self->context_menu), GTK_WIDGET (self));

  g_signal_connect (self->vte, "termprop-changed", G_CALLBACK (on_termprop_changed), self);
  g_signal_connect (self->vte, "child-exited", G_CALLBACK (on_child_exited), self);
  g_signal_connect (self->vte, "selection-changed", G_CALLBACK (on_selection_changed), self);
  g_signal_connect (self->vte, "hyperlink-hover-uri-changed", G_CALLBACK (on_hyperlink_hover_uri_changed), self);

  gtk_widget_action_set_enabled (GTK_WIDGET (self), "terminal.copy", FALSE);
  gtk_widget_action_set_enabled (GTK_WIDGET (self), "terminal.copy-html", FALSE);

  setup_url_matching (self);
  setup_controllers (self);
}

BtTerminal *
bt_terminal_new (GSettings *settings,
                 const char *message,
                 const char *working_directory)
{
  BtTerminal *self;

  g_return_val_if_fail (G_IS_SETTINGS (settings), NULL);

  self = g_object_new (BT_TYPE_TERMINAL, NULL);
  self->settings = g_object_ref (settings);

  load_settings (self);
  g_signal_connect_swapped (settings, "changed", G_CALLBACK (load_settings), self);
  g_signal_connect_swapped (adw_style_manager_get_default (), "notify::dark", G_CALLBACK (apply_theme), self);

  spawn_shell (self, working_directory);
  if (message)
    vte_terminal_feed (self->vte, message, -1);

  return self;
}

char *
bt_terminal_dup_current_directory (BtTerminal *self)
{
  g_autoptr (GUri) uri = NULL;

  g_return_val_if_fail (BT_IS_TERMINAL (self), NULL);

  uri = vte_terminal_ref_termprop_uri (self->vte, VTE_TERMPROP_CURRENT_DIRECTORY_URI);
  if (uri == NULL || g_strcmp0 (g_uri_get_scheme (uri), "file") != 0)
    return NULL;
  return g_strdup (g_uri_get_path (uri));
}

void
bt_terminal_zoom_in (BtTerminal *self)
{
  g_return_if_fail (BT_IS_TERMINAL (self));

  vte_terminal_set_font_scale (self->vte, MIN (vte_terminal_get_font_scale (self->vte) + BT_ZOOM_STEP, BT_ZOOM_MAX));
}

void
bt_terminal_zoom_out (BtTerminal *self)
{
  g_return_if_fail (BT_IS_TERMINAL (self));

  vte_terminal_set_font_scale (self->vte, MAX (vte_terminal_get_font_scale (self->vte) - BT_ZOOM_STEP, BT_ZOOM_MIN));
}

void
bt_terminal_zoom_reset (BtTerminal *self)
{
  g_return_if_fail (BT_IS_TERMINAL (self));

  vte_terminal_set_font_scale (self->vte, 1.0);
}
