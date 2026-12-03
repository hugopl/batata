/* bt-theme.h - Terminal color themes.
 *
 * Part of the Batata portable core: plain C11, no GLib/GTK dependencies.
 *
 * Themes are JSON files in pairs, `<name>-light.json` and `<name>-dark.json`, the frontend picks the variant
 * according to the system dark/light preference.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BT_THEME_PALETTE_SIZE 16

typedef struct {
  float red;
  float green;
  float blue;
  float alpha;
} BtColor;

typedef struct {
  char   *name;
  char   *comment;
  BtColor foreground;
  BtColor background;
  BtColor palette[BT_THEME_PALETTE_SIZE];
} BtTheme;

/* Parses "#rgb", "#rgba", "#rrggbb" or "#rrggbbaa". */
bool     bt_color_parse      (BtColor *color, const char *str);
float    bt_color_brightness (const BtColor *color);

/* Return NULL on error, setting @error (to be freed with free()) when not NULL. */
BtTheme *bt_theme_parse      (const char *json, char **error);
BtTheme *bt_theme_load_file  (const char *path, char **error);
void     bt_theme_free       (BtTheme *theme);
/* A theme is dark if it has a bright foreground color. */
bool     bt_theme_is_dark    (const BtTheme *theme);

typedef struct _BtThemeRegistry BtThemeRegistry;

BtThemeRegistry *bt_theme_registry_new          (void);
void             bt_theme_registry_free         (BtThemeRegistry *registry);
/* Loads all themes from @dir, returns the number of themes loaded. Themes with the same name of already loaded
 * themes replace them. Errors are appended to @errors (one per line, to be freed with free()) when not NULL. */
size_t           bt_theme_registry_load_dir     (BtThemeRegistry *registry, const char *dir, char **errors);
size_t           bt_theme_registry_get_n_themes (const BtThemeRegistry *registry);
/* Theme names, sorted alphabetically. */
const char      *bt_theme_registry_get_name     (const BtThemeRegistry *registry, size_t index);
/* Returns NULL if not found. */
const BtTheme   *bt_theme_registry_lookup       (const BtThemeRegistry *registry, const char *name, bool dark);
/* Like lookup, but falls back to the Adwaita theme, or any theme if there's no Adwaita theme. */
const BtTheme   *bt_theme_registry_get          (const BtThemeRegistry *registry, const char *name, bool dark);

#ifdef __cplusplus
}
#endif
