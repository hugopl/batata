/* bt-log.h - Log level handling for the --log-level command line option.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <glib.h>

G_BEGIN_DECLS

/* Accepts "debug", "info", "message", "warning", "critical" and "error". */
gboolean bt_log_set_level (const char *level, GError **error);

G_END_DECLS
