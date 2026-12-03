/* bt-log.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-log.h"

static GLogLevelFlags max_level = G_LOG_LEVEL_WARNING;

static GLogWriterOutput
bt_log_writer (GLogLevelFlags log_level,
               const GLogField *fields,
               gsize n_fields,
               gpointer user_data)
{
  if ((log_level & G_LOG_LEVEL_MASK) > max_level)
    return G_LOG_WRITER_HANDLED;

  return g_log_writer_default (log_level, fields, n_fields, user_data);
}

gboolean
bt_log_set_level (const char *level,
                  GError **error)
{
  static const struct {
    const char    *name;
    GLogLevelFlags level;
  } levels[] = {
    { "debug", G_LOG_LEVEL_DEBUG },
    { "info", G_LOG_LEVEL_INFO },
    { "message", G_LOG_LEVEL_MESSAGE },
    { "warning", G_LOG_LEVEL_WARNING },
    { "critical", G_LOG_LEVEL_CRITICAL },
    { "error", G_LOG_LEVEL_ERROR },
  };

  for (gsize i = 0; i < G_N_ELEMENTS (levels); i++)
    {
      if (g_ascii_strcasecmp (level, levels[i].name) != 0)
        continue;

      max_level = levels[i].level;
      g_log_set_debug_enabled (max_level >= G_LOG_LEVEL_INFO);
      g_log_set_writer_func (bt_log_writer, NULL, NULL);
      return TRUE;
    }

  g_set_error (error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
               "Invalid log level “%s”, use debug, info, message, warning, critical or error", level);
  return FALSE;
}
