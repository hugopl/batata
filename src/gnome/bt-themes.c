/* bt-themes.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-themes.h"

#include <adwaita.h>
#include <stdlib.h>

static void
load_dir (BtThemeRegistry *registry,
          const char *dir)
{
  char *errors = NULL;
  size_t n_loaded;

  if (dir == NULL || !g_file_test (dir, G_FILE_TEST_IS_DIR))
    return;

  n_loaded = bt_theme_registry_load_dir (registry, dir, &errors);
  g_debug ("Loaded %zu themes from %s", n_loaded, dir);
  if (errors)
    g_warning ("Error loading themes: %s", errors);
  free (errors);
}

BtThemeRegistry *
bt_themes_get_default (void)
{
  static BtThemeRegistry *registry;

  if (registry == NULL)
    {
      g_autofree char *user_dir = g_build_filename (g_get_user_data_dir (), "batata", "themes", NULL);

      registry = bt_theme_registry_new ();
#ifdef BT_SOURCE_THEMES_DIR
      /* Development builds can run from the source tree. */
      load_dir (registry, BT_SOURCE_THEMES_DIR);
#endif
      load_dir (registry, BT_PKGDATADIR "/themes");
      /* User themes override system ones. */
      load_dir (registry, user_dir);
      load_dir (registry, g_getenv ("BATATA_THEMES_DIR"));

      if (bt_theme_registry_get_n_themes (registry) == 0)
        g_critical ("No themes found, tried %s and %s", BT_PKGDATADIR "/themes", user_dir);
    }
  return registry;
}

const BtTheme *
bt_themes_get_current (const char *name)
{
  gboolean dark = adw_style_manager_get_dark (adw_style_manager_get_default ());

  return bt_theme_registry_get (bt_themes_get_default (), name, dark);
}

const char **
bt_themes_dup_names (void)
{
  BtThemeRegistry *registry = bt_themes_get_default ();
  size_t n_themes = bt_theme_registry_get_n_themes (registry);
  const char **names = g_new0 (const char *, n_themes + 1);

  for (size_t i = 0; i < n_themes; i++)
    names[i] = bt_theme_registry_get_name (registry, i);
  return names;
}

void
bt_color_to_gdk_rgba (const BtColor *color,
                      GdkRGBA *rgba)
{
  rgba->red = color->red;
  rgba->green = color->green;
  rgba->blue = color->blue;
  rgba->alpha = color->alpha;
}
