/* bt-theme.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-theme.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bt-json.h"
#include "bt-utils.h"

#define FALLBACK_THEME "Adwaita"

static int
hex_digit (char c)
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

bool
bt_color_parse (BtColor *color,
                const char *str)
{
  int components[4] = { 0, 0, 0, 255 };
  size_t len;
  int digits;

  if (str == NULL || str[0] != '#')
    return false;

  str++;
  len = strlen (str);
  if (len == 3 || len == 4)
    digits = 1;
  else if (len == 6 || len == 8)
    digits = 2;
  else
    return false;

  for (size_t i = 0; i < len / (size_t) digits; i++)
    {
      int hi = hex_digit (str[i * (size_t) digits]);
      int lo = digits == 2 ? hex_digit (str[i * 2 + 1]) : hi;

      if (hi < 0 || lo < 0)
        return false;
      components[i] = hi * 16 + lo;
    }

  color->red = (float) components[0] / 255.0f;
  color->green = (float) components[1] / 255.0f;
  color->blue = (float) components[2] / 255.0f;
  color->alpha = (float) components[3] / 255.0f;
  return true;
}

float
bt_color_brightness (const BtColor *color)
{
  return ((color->red * 299.0f) + (color->green * 587.0f) + (color->blue * 114.0f)) / 1000.0f;
}

static bool
parse_color_field (const BtJson *json,
                   const char *key,
                   BtColor *color,
                   char **error)
{
  const char *value = bt_json_object_get_string (json, key);
  BtStrBuf buf;

  if (value && bt_color_parse (color, value))
    return true;

  bt_strbuf_init (&buf);
  bt_strbuf_printf (&buf, "Invalid or missing color \"%s\": %s", key, value ? value : "(null)");
  *error = bt_strbuf_steal (&buf);
  return false;
}

BtTheme *
bt_theme_parse (const char *text,
                char **error)
{
  char *local_error = NULL;
  BtJson *json = bt_json_parse (text, &local_error);
  const BtJson *palette;
  const char *name;
  const char *comment;
  BtTheme *theme = NULL;

  if (json == NULL)
    goto out;

  name = bt_json_object_get_string (json, "name");
  comment = bt_json_object_get_string (json, "comment");
  if (name == NULL)
    {
      local_error = bt_strdup ("Missing theme name");
      goto out;
    }

  theme = bt_malloc0 (sizeof (BtTheme));
  theme->name = bt_strdup (name);
  theme->comment = bt_strdup (comment ? comment : "");

  if (!parse_color_field (json, "foreground-color", &theme->foreground, &local_error) ||
      !parse_color_field (json, "background-color", &theme->background, &local_error))
    goto out;

  palette = bt_json_object_get (json, "palette");
  if (palette == NULL || palette->type != BT_JSON_ARRAY || palette->len != BT_THEME_PALETTE_SIZE)
    {
      local_error = bt_strdup ("The palette must be an array of 16 colors");
      goto out;
    }

  for (size_t i = 0; i < BT_THEME_PALETTE_SIZE; i++)
    {
      const BtJson *item = palette->items[i];

      if (item->type != BT_JSON_STRING || !bt_color_parse (&theme->palette[i], item->string))
        {
          local_error = bt_strdup ("Invalid palette color");
          goto out;
        }
    }

out:
  bt_json_free (json);
  if (local_error)
    {
      bt_theme_free (theme);
      theme = NULL;
    }

  if (error)
    *error = local_error;
  else
    free (local_error);
  return theme;
}

static char *
read_file (const char *path)
{
  FILE *file = fopen (path, "rb");
  BtStrBuf buf;
  char chunk[4096];
  size_t n;

  if (file == NULL)
    return NULL;

  bt_strbuf_init (&buf);
  bt_strbuf_append (&buf, "");
  while ((n = fread (chunk, 1, sizeof (chunk), file)) > 0)
    bt_strbuf_append_n (&buf, chunk, n);
  fclose (file);
  return bt_strbuf_steal (&buf);
}

BtTheme *
bt_theme_load_file (const char *path,
                    char **error)
{
  char *contents = read_file (path);
  char *local_error = NULL;
  BtTheme *theme;

  if (contents == NULL)
    {
      if (error)
        {
          BtStrBuf buf;

          bt_strbuf_init (&buf);
          bt_strbuf_printf (&buf, "%s: can't read file", path);
          *error = bt_strbuf_steal (&buf);
        }
      return NULL;
    }

  theme = bt_theme_parse (contents, &local_error);
  free (contents);
  if (local_error && error)
    {
      BtStrBuf buf;

      bt_strbuf_init (&buf);
      bt_strbuf_printf (&buf, "%s: %s", path, local_error);
      *error = bt_strbuf_steal (&buf);
    }
  free (local_error);
  return theme;
}

void
bt_theme_free (BtTheme *theme)
{
  if (theme == NULL)
    return;

  free (theme->name);
  free (theme->comment);
  free (theme);
}

bool
bt_theme_is_dark (const BtTheme *theme)
{
  return bt_color_brightness (&theme->foreground) > 0.5f;
}

/* Registry */

typedef struct {
  BtTheme *light;
  BtTheme *dark;
} ThemePair;

struct _BtThemeRegistry {
  ThemePair *pairs;
  size_t     len;
};

BtThemeRegistry *
bt_theme_registry_new (void)
{
  return bt_malloc0 (sizeof (BtThemeRegistry));
}

static void
theme_pair_clear (ThemePair *pair)
{
  if (pair->dark != pair->light)
    bt_theme_free (pair->dark);
  bt_theme_free (pair->light);
  pair->light = pair->dark = NULL;
}

void
bt_theme_registry_free (BtThemeRegistry *registry)
{
  if (registry == NULL)
    return;

  for (size_t i = 0; i < registry->len; i++)
    theme_pair_clear (&registry->pairs[i]);
  free (registry->pairs);
  free (registry);
}

static ThemePair *
find_pair (const BtThemeRegistry *registry,
           const char *name)
{
  for (size_t i = 0; i < registry->len; i++)
    {
      if (strcmp (registry->pairs[i].light->name, name) == 0)
        return &registry->pairs[i];
    }
  return NULL;
}

static int
compare_pairs (const void *a,
               const void *b)
{
  return strcmp (((const ThemePair *) a)->light->name, ((const ThemePair *) b)->light->name);
}

static void
add_pair (BtThemeRegistry *registry,
          BtTheme *first,
          BtTheme *second)
{
  ThemePair pair;
  ThemePair *existing;

  if (second == NULL)
    second = first;

  if (bt_theme_is_dark (first))
    {
      pair.light = second;
      pair.dark = first;
    }
  else
    {
      pair.light = first;
      pair.dark = second;
    }

  existing = find_pair (registry, pair.light->name);
  if (existing)
    {
      theme_pair_clear (existing);
      *existing = pair;
      return;
    }

  registry->pairs = bt_realloc (registry->pairs, (registry->len + 1) * sizeof (ThemePair));
  registry->pairs[registry->len++] = pair;
  qsort (registry->pairs, registry->len, sizeof (ThemePair), compare_pairs);
}

/* Returns the theme base name, i.e. the file name without "-dark.json"/"-light.json", NULL if not a theme. */
static char *
theme_base_name (const char *file_name)
{
  static const char *suffixes[] = { "-dark.json", "-light.json" };
  size_t len = strlen (file_name);

  for (size_t i = 0; i < 2; i++)
    {
      size_t suffix_len = strlen (suffixes[i]);

      if (len > suffix_len && strcmp (file_name + len - suffix_len, suffixes[i]) == 0)
        return bt_strndup (file_name, len - suffix_len);
    }
  return NULL;
}

static void
append_error (char **errors,
              const char *error)
{
  BtStrBuf buf;

  if (errors == NULL || error == NULL)
    return;

  bt_strbuf_init (&buf);
  if (*errors)
    {
      bt_strbuf_append (&buf, *errors);
      bt_strbuf_append_c (&buf, '\n');
      free (*errors);
    }
  bt_strbuf_append (&buf, error);
  *errors = bt_strbuf_steal (&buf);
}

static BtTheme *
load_variant (const char *dir,
              const char *base,
              const char *variant,
              char **errors)
{
  BtStrBuf path;
  char *error = NULL;
  BtTheme *theme;

  bt_strbuf_init (&path);
  bt_strbuf_printf (&path, "%s/%s-%s.json", dir, base, variant);
  theme = bt_theme_load_file (path.str, &error);
  /* Missing variants aren't errors. */
  if (theme == NULL && strstr (error ? error : "", "can't read file") == NULL)
    append_error (errors, error);
  free (error);
  bt_strbuf_clear (&path);
  return theme;
}

size_t
bt_theme_registry_load_dir (BtThemeRegistry *registry,
                            const char *dir,
                            char **errors)
{
  BtPtrArray bases = { NULL, 0, 0 };
  DIR *handle = opendir (dir);
  struct dirent *entry;
  size_t n_loaded = 0;

  if (handle == NULL)
    return 0;

  while ((entry = readdir (handle)) != NULL)
    {
      char *base = theme_base_name (entry->d_name);
      bool known = false;

      if (base == NULL)
        continue;

      for (size_t i = 0; i < bases.len; i++)
        known = known || strcmp (bases.data[i], base) == 0;

      if (known)
        free (base);
      else
        bt_ptr_array_append (&bases, base);
    }
  closedir (handle);

  for (size_t i = 0; i < bases.len; i++)
    {
      BtTheme *light = load_variant (dir, bases.data[i], "light", errors);
      BtTheme *dark = load_variant (dir, bases.data[i], "dark", errors);

      if (light || dark)
        {
          add_pair (registry, light ? light : dark, light ? dark : NULL);
          n_loaded++;
        }
      free (bases.data[i]);
    }
  bt_ptr_array_clear (&bases);
  return n_loaded;
}

size_t
bt_theme_registry_get_n_themes (const BtThemeRegistry *registry)
{
  return registry->len;
}

const char *
bt_theme_registry_get_name (const BtThemeRegistry *registry,
                            size_t index)
{
  return index < registry->len ? registry->pairs[index].light->name : NULL;
}

const BtTheme *
bt_theme_registry_lookup (const BtThemeRegistry *registry,
                          const char *name,
                          bool dark)
{
  ThemePair *pair = name ? find_pair (registry, name) : NULL;

  if (pair == NULL)
    return NULL;
  return dark ? pair->dark : pair->light;
}

const BtTheme *
bt_theme_registry_get (const BtThemeRegistry *registry,
                       const char *name,
                       bool dark)
{
  const BtTheme *theme = bt_theme_registry_lookup (registry, name, dark);

  if (theme == NULL)
    theme = bt_theme_registry_lookup (registry, FALLBACK_THEME, dark);
  if (theme == NULL && registry->len)
    theme = dark ? registry->pairs[0].dark : registry->pairs[0].light;
  return theme;
}
