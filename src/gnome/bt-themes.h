/* bt-themes.h - Glue between the core theme registry and GTK.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <gdk/gdk.h>

#include "bt-theme.h"

G_BEGIN_DECLS

/* The registry with all installed themes, loaded on first use. */
BtThemeRegistry *bt_themes_get_default (void);
/* The theme named @name (or the fallback theme) in the variant matching the current style (dark/light). */
const BtTheme   *bt_themes_get_current (const char *name);
/* Theme names, NULL terminated, to be freed with g_free() (the strings are owned by the registry). */
const char     **bt_themes_dup_names   (void);
void             bt_color_to_gdk_rgba  (const BtColor *color, GdkRGBA *rgba);

G_END_DECLS
