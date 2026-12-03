/* bt-config.h - Application identity and settings keys shared by all frontends.
 *
 * Part of the Batata portable core: plain C11, no GLib/GTK dependencies.
 *
 * Frontends store the settings using the platform native mechanism (GSettings, NSUserDefaults, ...), but use
 * the same key names and semantics.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define BT_APPLICATION_NAME         "Batata"
#define BT_APPLICATION_ID           "io.github.hugopl.Batata"
#define BT_DROPDOWN_APPLICATION_ID  "io.github.hugopl.Batata.Dropdown"
#define BT_RESOURCE_BASE_PATH       "/io/github/hugopl/Batata"
#define BT_WEBSITE                  "https://github.com/hugopl/batata"
#define BT_ISSUE_URL                "https://github.com/hugopl/batata/issues"
#define BT_DEVELOPER                "Hugo Parente Lima <hugo.pl@gmail.com>"
#define BT_SHELL_EXTENSION_UUID     "batata@hugopl.github.io"

#ifndef BT_VERSION
#define BT_VERSION "unknown"
#endif

/* Settings keys */
#define BT_SETTING_FONT                    "font"
#define BT_SETTING_CUSTOM_FONT             "custom-font"
#define BT_SETTING_THEME                   "theme"
#define BT_SETTING_BRIGHT_COLORS_FOR_BOLD  "bright-colors-for-bold"
#define BT_SETTING_SCROLLBACK_LINES        "scrollback-lines"
#define BT_SETTING_LOGIN_SHELL             "login-shell"
#define BT_SETTING_EXIT_ACTION             "exit-action"
#define BT_SETTING_SHOW_HELP_TERMINAL      "show-help-terminal"
#define BT_SETTING_DROPDOWN_SHORTCUT       "dropdown-shortcut"
#define BT_SETTING_DROPDOWN_MONITOR        "dropdown-monitor"
#define BT_SETTING_ASK_TO_ENABLE_EXTENSION "ask-to-enable-extension"

/* Values of the exit-action setting. */
typedef enum {
  BT_EXIT_ACTION_CLOSE,
  BT_EXIT_ACTION_RESTART,
  BT_EXIT_ACTION_HOLD,
} BtExitAction;

/* Zoom step and limits for the terminal font scale. */
#define BT_ZOOM_STEP 0.1
#define BT_ZOOM_MIN  0.3
#define BT_ZOOM_MAX  4.0

#ifdef __cplusplus
}
#endif
