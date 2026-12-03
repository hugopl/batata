/* bt-text.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-text.h"

#include <stdbool.h>
#include <string.h>

#include "bt-utils.h"

const char *const BT_HELP_MESSAGE =
  "                      \033[33m✧*̥˚ 🥔 *̥˚✧\033[0m\r\n\r\n"
  "  \033[32mAlt+Arrow\033[0m        Focus stack at that direction.\r\n"
  "  \033[32mAlt+Shift+Arrow\033[0m  Move terminals between stacks.\r\n\r\n"
  "  \033[32mCtrl+Shift+N\033[0m     Spawn a new terminal to the current stack.\r\n"
  "  \033[32mCtrl+Shift+T\033[0m     Spawn a new terminal in a new tab.\r\n"
  "  \033[32mCtrl+Shift+X\033[0m     Maximize/restore the current terminal.\r\n"
  "  \033[32mCtrl+Tab\033[0m         Cycle between terminals.\r\n"
  "  \033[32mCtrl+,\033[0m           Open preferences.\r\n"
  "  \033[32mCtrl+?\033[0m           See all shortcuts.\r\n"
  "                   \033[33m⊱ ─── ⋅ʚ♡ɞ⋅ ─── ⊰\033[0m\r\n\r\n";

/* Copyright (c) 2011-2017 elementary LLC. (https://elementary.io)
 * From: https://github.com/elementary/terminal/blob/c3e36fb2ab64c18028ff2b4a6da5bfb2171c1c04/src/Widgets/TerminalWidget.vala
 */
#define USERCHARS       "-[:alnum:]"
#define USERCHARS_CLASS "[" USERCHARS "]"
#define PASSCHARS_CLASS "[-[:alnum:]\\Q,?;.:/!%$^*&~\"#'\\E]"
#define HOSTCHARS_CLASS "[-[:alnum:]]"
#define HOST            HOSTCHARS_CLASS "+(\\." HOSTCHARS_CLASS "+)*"
#define PORT            "(?:\\:[[:digit:]]{1,5})?"
#define PATHCHARS_CLASS "[-[:alnum:]\\Q_$.+!*,;:@&=?/~#%\\E]"
#define PATHTERM_CLASS  "[^\\Q]'.}>) \t\r\n,\"\\E]"
#define SCHEME          "(?:news:|telnet:|nntp:|file:|https?:|ftps?:|sftp:|webcal:" \
                        "|irc:|sftp:|ldaps?:|nfs:|smb:|rsync:|ssh:|rlogin:|telnet:|git:" \
                        "|git\\+ssh:|bzr:|bzr\\+ssh:|svn:|svn\\+ssh:|hg:|mailto:|magnet:)"
#define USERPASS        USERCHARS_CLASS "+(?:" PASSCHARS_CLASS "+)?"
#define URLPATH         "(?:(/" PATHCHARS_CLASS "+(?:[(]" PATHCHARS_CLASS "*[)])*" PATHCHARS_CLASS "*)*" \
                        PATHTERM_CLASS ")?"

const char *const BT_URL_PATTERNS[] = {
  SCHEME "//(?:" USERPASS "\\@)?" HOST PORT URLPATH,
  "(?:www|ftp)" HOSTCHARS_CLASS "*\\." HOST PORT URLPATH,
  "(?:callto:|h323:|sip:)" USERCHARS_CLASS "[" USERCHARS ".]*(?:" PORT "/[a-z0-9]+)?\\@" HOST,
  "(?:mailto:)?" USERCHARS_CLASS "[" USERCHARS ".]*\\@" HOSTCHARS_CLASS "+\\." HOST,
  "(?:news:|man:|info:)[[:alnum:]\\Q^_{|}~!\"#$%&'()*+,./;:=?`\\E]+",
};

const size_t BT_N_URL_PATTERNS = sizeof (BT_URL_PATTERNS) / sizeof (BT_URL_PATTERNS[0]);

char *
bt_path_abbreviate_home (const char *path,
                         const char *home)
{
  size_t home_len;
  BtStrBuf buf;

  if (path == NULL)
    return bt_strdup ("");
  if (home == NULL || home[0] == '\0')
    return bt_strdup (path);

  home_len = strlen (home);
  while (home_len > 1 && home[home_len - 1] == '/')
    home_len--;

  if (strncmp (path, home, home_len) != 0)
    return bt_strdup (path);
  if (path[home_len] == '\0')
    return bt_strdup ("~");
  if (path[home_len] != '/')
    return bt_strdup (path);

  bt_strbuf_init (&buf);
  bt_strbuf_append_c (&buf, '~');
  bt_strbuf_append (&buf, path + home_len);
  return bt_strbuf_steal (&buf);
}

char *
bt_format_terminal_title (const char *title,
                          const char *directory)
{
  bool has_title = title && title[0];
  bool has_dir = directory && directory[0];
  BtStrBuf buf;

  if (!has_dir)
    return bt_strdup (has_title ? title : "");
  if (!has_title)
    return bt_strdup (directory);

  bt_strbuf_init (&buf);
  bt_strbuf_printf (&buf, "%s (%s)", title, directory);
  return bt_strbuf_steal (&buf);
}
