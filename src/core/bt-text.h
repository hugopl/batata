/* bt-text.h - User visible texts and text helpers shared by all frontends.
 *
 * Part of the Batata portable core: plain C11, no GLib/GTK dependencies.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Text fed to the help terminal shown at startup, it contains ANSI escape sequences. */
extern const char *const BT_HELP_MESSAGE;

/* PCRE2 patterns used to highlight URLs in the terminal. */
extern const char *const BT_URL_PATTERNS[];
extern const size_t      BT_N_URL_PATTERNS;

/* Replaces the @home prefix of @path by "~". Returns a newly allocated string to be freed with free(). */
char *bt_path_abbreviate_home (const char *path, const char *home);

/* Returns "title (dir)", or just one of them if the other is empty. To be freed with free(). */
char *bt_format_terminal_title (const char *title, const char *directory);

#ifdef __cplusplus
}
#endif
