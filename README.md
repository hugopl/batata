<p align="center">
  <img src="./data/icons/hicolor/scalable/apps/io.github.hugopl.Batata.svg" width=252 alt="Batata logo" /><br>
</p>

# Batata 🥔

Batata is a Gnome/GTK4 tiled terminal emulator for people that
need to have several terminals open at the same time and want to easily
navigate between them. Something similar to [Tilix](https://github.com/gnunn1/tilix)/[tmux]()/[Terminator](https://github.com/gnome-terminator/terminator)
but flavored to my taste.

## Demo

Here's an ugly demo where a forget to showcase that it support tabs too!!

[![Batata Terminal demo](https://img.youtube.com/vi/SdpsOAt3JpI/0.jpg)](https://www.youtube.com/watch?v=SdpsOAt3JpI)

# Shortcuts YOU NEED TO KNOW

| Action           | Shorcut                                     |
|------------------|---------------------------------------------|
| Ctrl+Shift+N     | Spawn a new terminal in current stack.      |
| Alt+Shift+Arrows | Move terminal to that direction.            |
| Alt+Arrows       | Focus the terminal that direction.          |
| Ctrl+Shift+X     | Maximize/restore current terminal.          |
| Ctrl+Tab         | Cycle terminals in most recently used order.|
| Ctrl+Shift+T     | Spawns a new terminal in a new tab.         |
| Alt+Numbers      | Show tabs 1-9.                              |
| Ctrl+?           | Show all shortcuts.                         |

# Drop down terminal

Batata can work as a drop down (Quake style) terminal on GNOME Shell (Wayland), shown/hidden with
**F12**. It needs the Batata GNOME Shell extension, installed by `make install`. On Wayland GNOME Shell
only loads new extensions after you log out and in again, then Batata asks you to enable it on its next
start, or you can enable it yourself:

```
gnome-extensions enable batata@hugopl.github.io
```

The monitor where the terminal is shown and the shortcut can be changed at Batata preferences, under
*Behavior*. The drop down terminal is a separated Batata instance (`batata --dropdown`), started on the
first time you press the shortcut.

To install just the extension for your user (useful during development) use `make install-extension`.

# Why this name?

[Lucas Schulze](https://github.com/lucschulze) uses the word "potato" and/or "batata" as values for things when debugging stuff, everyone likes batatas.

# Current Status

As a _eat your own dog food_ enthusiast I currently using it every day, however it still
may eat your terminals.

Batata was originally written in [Crystal](https://crystal-lang.org/), it's now written in C. The Crystal
version lives in the `old/` directory for reference.

- [ ] Fancy widget to choose themes.
- [ ] Move widget from one tab to another when move(:left/:right) returns false.
- [ ] Show terminals from all tabs in the switcher in different columns.
- [ ] Add support for translations.
- [ ] macOS frontend.

## Installation

### ArchLinux

It's available on AUR.

```
yay -S batata
batata
```

### Flatpak

Not yet on flathub, but you can build and install it doing:

```
make flatpak
flatpak run io.github.hugopl.Batata
```

### From Source

You need a C11 compiler, GNU make and the development packages for GTK >= 4.12, libadwaita >= 1.8 and
VTE for GTK4 >= 0.78.

```
make && sudo make install && sudo make post-install
batata
```

## Development

```
make debug        # Development build with address/undefined behavior sanitizers at build/debug/batata
make run          # Runs the development build from the source tree, use ARGS="--log-level=debug" for logs
make test         # Unit tests for the portable core, they don't need a display
make test-gnome   # Smoke test of the GNOME frontend, uses xvfb-run when available
```

Development builds are not unique applications, so they can run alongside an installed Batata, and they use the
themes from the source tree. Press F9 on a development build to log the tiling tree of the current tab.

### Architecture

The code is split in two layers with a strict boundary between them, so Batata can get other frontends (e.g. a
native macOS one, without GTK) reusing all the terminal tiling logic.

```
src/core/    Portable core: plain C11 + libc only, no GLib, no GTK.
src/gnome/   GNOME frontend: GTK4, libadwaita and VTE. Depends on the core.
tests/       Unit tests for the core, plus a smoke test for the GNOME frontend (tests/gnome).
data/        Desktop files, AppStream metainfo, GSettings schema, icons and color themes.
```

The Makefile builds the core as a static library (`libbatata-core.a`) without any pkg-config flags, so any
toolkit dependency sneaking into it fails to build.

**Core** (`src/core`):

| Module         | What it does                                                                         |
|----------------|--------------------------------------------------------------------------------------|
| `bt-tiling`    | The tiling model: a tree of splits whose leaves are stacks of items, plus the most recently used chain of stacks. Focus, move, split, maximize and tree normalization live here. Items are opaque handles with a `user_data` pointer to the frontend view. |
| `bt-geometry`  | Directions, orientations and rectangles.                                             |
| `bt-cycler`    | Ctrl+Tab cycling state.                                                              |
| `bt-theme`     | Color themes and the registry grouping their dark/light variants.                    |
| `bt-json`      | Minimal JSON reader used by the themes.                                              |
| `bt-text`      | Help message, URL regular expressions (PCRE2) and title formatting.                  |
| `bt-config`    | Application ID and the settings keys/values shared by all frontends.                 |

**GNOME frontend** (`src/gnome`), each file is a GObject class following GNOME conventions (`G_DECLARE_*`,
composite templates in `.ui` files, widget actions, `AdwApplication` auto loading `style.css`, icons and the
shortcuts dialog from GResources):

| Module                  | What it does                                                                |
|-------------------------|-----------------------------------------------------------------------------|
| `bt-application`        | `AdwApplication`, command line options and global shortcuts.                |
| `bt-window`             | Main window, window actions, about dialog.                                  |
| `bt-tab-view`           | Tabs, each one with a `BtDesktop`.                                          |
| `bt-desktop`            | The tiling widget, the view of a `BtTiling`: layout, animations, keyboard navigation. Also a `GListModel` of its items in MRU order. |
| `bt-switcher`           | Ctrl+Tab popup.                                                             |
| `bt-item`               | Base widget for tiled items.                                                |
| `bt-terminal`           | `BtItem` with a `VteTerminal`: shell spawning, context menu, URL handling.  |
| `bt-preferences-dialog` | Preferences, bound to GSettings.                                            |
| `bt-shell-extension`    | Asks to enable the GNOME Shell extension used by the drop down terminal.    |
| `bt-themes`             | Loads the core themes from the install directories and converts colors.     |
| `bt-log`                | `--log-level` handling.                                                     |

### Porting to another platform

A new frontend (e.g. `src/macos/` using AppKit and a terminal view like SwiftTerm) needs to:

1. Create a `BtTiling` per tab and call its operations (`bt_tiling_add_item`, `bt_tiling_move`, `bt_tiling_focus`,
   ...) from its own key handling.
2. After each operation mirror the item state (`bt_tile_item_get_visible/selected/maximized/stack_size/color`)
   on its views and position them with `bt_tiling_allocate`. Call `bt_tiling_settle` once layout animations end.
3. Load themes with `BtThemeRegistry` and store settings natively (e.g. `NSUserDefaults`) using the keys in
   `bt-config.h`.

The core headers are C++ friendly and only depend on libc and POSIX `dirent.h`.

## Contributors

- [Hugo Parente Lima](https://github.com/hugopl) - creator and maintainer
