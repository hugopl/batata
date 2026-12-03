/* bt-terminal.h - A terminal item, wrapping a VteTerminal.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <gio/gio.h>

#include "bt-item.h"

G_BEGIN_DECLS

#define BT_TYPE_TERMINAL (bt_terminal_get_type ())

G_DECLARE_FINAL_TYPE (BtTerminal, bt_terminal, BT, TERMINAL, BtItem)

/* Spawns the user shell in @working_directory (NULL for the current one) and feeds @message to the terminal
 * (NULL for none). */
BtTerminal *bt_terminal_new                   (GSettings *settings,
                                               const char *message,
                                               const char *working_directory);
/* Current directory of the shell, if it reports it. */
char       *bt_terminal_dup_current_directory (BtTerminal *self);
void        bt_terminal_zoom_in               (BtTerminal *self);
void        bt_terminal_zoom_out              (BtTerminal *self);
void        bt_terminal_zoom_reset            (BtTerminal *self);

G_END_DECLS
