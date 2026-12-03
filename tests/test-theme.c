/* test-theme.c - Tests for themes, JSON reader and text helpers.
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-test.h"

#include <dirent.h>
#include <math.h>

#include "bt-json.h"
#include "bt-text.h"
#include "bt-theme.h"
#include "bt-utils.h"

#ifndef BT_THEMES_SOURCE_DIR
#error "BT_THEMES_SOURCE_DIR must be defined"
#endif

static char *
theme_path (const char *file_name)
{
  BtStrBuf buf;

  bt_strbuf_init (&buf);
  bt_strbuf_printf (&buf, "%s/%s", BT_THEMES_SOURCE_DIR, file_name);
  return bt_strbuf_steal (&buf);
}

static void
test_can_load_all_themes (void)
{
  DIR *dir = opendir (BT_THEMES_SOURCE_DIR);
  struct dirent *entry;
  int n_themes = 0;

  BT_ASSERT (dir != NULL);
  while ((entry = readdir (dir)) != NULL)
    {
      char *path;
      char *error = NULL;
      BtTheme *theme;

      if (strstr (entry->d_name, ".json") == NULL)
        continue;

      path = theme_path (entry->d_name);
      theme = bt_theme_load_file (path, &error);
      if (error)
        fprintf (stderr, "  %s\n", error);
      free (path);
      free (error);
      BT_ASSERT (theme != NULL);
      bt_theme_free (theme);
      n_themes++;
    }
  closedir (dir);
  BT_ASSERT (n_themes > 0);
}

static void
test_can_identify_dark_themes (void)
{
  char *path = theme_path ("adwaita-dark.json");
  BtTheme *theme = bt_theme_load_file (path, NULL);

  free (path);
  BT_ASSERT (theme != NULL);
  BT_ASSERT (bt_theme_is_dark (theme));
  BT_ASSERT (strcmp (theme->name, "Adwaita") == 0);
  bt_theme_free (theme);

  path = theme_path ("adwaita-light.json");
  theme = bt_theme_load_file (path, NULL);
  free (path);
  BT_ASSERT (theme != NULL);
  BT_ASSERT (!bt_theme_is_dark (theme));
  bt_theme_free (theme);
}

static void
test_registry_groups_dark_and_light_themes (void)
{
  BtThemeRegistry *registry = bt_theme_registry_new ();
  char *errors = NULL;
  const BtTheme *light;
  const BtTheme *dark;

  BT_ASSERT (bt_theme_registry_load_dir (registry, BT_THEMES_SOURCE_DIR, &errors) > 0);
  BT_ASSERT (errors == NULL);

  light = bt_theme_registry_lookup (registry, "Adwaita", false);
  dark = bt_theme_registry_lookup (registry, "Adwaita", true);
  BT_ASSERT (light && dark && light != dark);
  BT_ASSERT (!bt_theme_is_dark (light));
  BT_ASSERT (bt_theme_is_dark (dark));

  BT_ASSERT (bt_theme_registry_lookup (registry, "Batata", false) == NULL);
  BT_ASSERT (bt_theme_registry_get (registry, "Batata", true) == dark);

  for (size_t i = 1; i < bt_theme_registry_get_n_themes (registry); i++)
    BT_ASSERT (strcmp (bt_theme_registry_get_name (registry, i - 1), bt_theme_registry_get_name (registry, i)) < 0);

  bt_theme_registry_free (registry);
}

static void
test_color_parse (void)
{
  BtColor color;

  BT_ASSERT (bt_color_parse (&color, "#FF0080"));
  BT_ASSERT (color.red == 1.0f && color.green == 0.0f && fabsf (color.blue - 128.0f / 255.0f) < 1e-6f);
  BT_ASSERT (color.alpha == 1.0f);
  BT_ASSERT (bt_color_parse (&color, "#fff8"));
  BT_ASSERT (color.green == 1.0f && fabsf (color.alpha - 136.0f / 255.0f) < 1e-6f);
  BT_ASSERT (!bt_color_parse (&color, "red"));
  BT_ASSERT (!bt_color_parse (&color, "#12345"));
  BT_ASSERT (!bt_color_parse (&color, "#GG0000"));
}

static void
test_json (void)
{
  char *error = NULL;
  BtJson *json = bt_json_parse ("{\"a\": [1, -2.5e1, true, false, null], \"b\": \"x\\u00e9\\n\", \"c\": {}}", &error);
  const BtJson *a;

  BT_ASSERT (json != NULL && error == NULL);
  a = bt_json_object_get (json, "a");
  BT_ASSERT (a && a->type == BT_JSON_ARRAY && a->len == 5);
  BT_ASSERT (a->items[1]->number == -25.0);
  BT_ASSERT (a->items[2]->boolean && !a->items[3]->boolean && a->items[4]->type == BT_JSON_NULL);
  BT_ASSERT (strcmp (bt_json_object_get_string (json, "b"), "x\xc3\xa9\n") == 0);
  BT_ASSERT (bt_json_object_get (json, "c")->type == BT_JSON_OBJECT);
  BT_ASSERT (bt_json_object_get (json, "d") == NULL);
  bt_json_free (json);

  BT_ASSERT (bt_json_parse ("{\"a\": }", &error) == NULL);
  BT_ASSERT (error != NULL);
  free (error);
  BT_ASSERT (bt_json_parse ("[1, 2] x", NULL) == NULL);
  BT_ASSERT (bt_json_parse ("\"unterminated", NULL) == NULL);
}

static void
test_path_abbreviate_home (void)
{
  BT_ASSERT_STR (bt_path_abbreviate_home ("/home/batata", "/home/batata"), "~");
  BT_ASSERT_STR (bt_path_abbreviate_home ("/home/batata/src", "/home/batata/"), "~/src");
  BT_ASSERT_STR (bt_path_abbreviate_home ("/home/batata2", "/home/batata"), "/home/batata2");
  BT_ASSERT_STR (bt_path_abbreviate_home ("/tmp", "/home/batata"), "/tmp");
  BT_ASSERT_STR (bt_path_abbreviate_home ("/tmp", NULL), "/tmp");
}

static void
test_format_terminal_title (void)
{
  BT_ASSERT_STR (bt_format_terminal_title ("vim", "~/src"), "vim (~/src)");
  BT_ASSERT_STR (bt_format_terminal_title ("vim", ""), "vim");
  BT_ASSERT_STR (bt_format_terminal_title (NULL, "~"), "~");
  BT_ASSERT_STR (bt_format_terminal_title (NULL, NULL), "");
}

int
main (void)
{
  BT_TEST (test_can_load_all_themes);
  BT_TEST (test_can_identify_dark_themes);
  BT_TEST (test_registry_groups_dark_and_light_themes);
  BT_TEST (test_color_parse);
  BT_TEST (test_json);
  BT_TEST (test_path_abbreviate_home);
  BT_TEST (test_format_terminal_title);
  return bt_test_finish ();
}
