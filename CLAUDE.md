# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What This Is

Batata is a GNOME tiled terminal emulator written in C11, using GTK4 (>= 4.12), libadwaita (>= 1.8) and VTE
(>= 0.78). It supports tiling terminals within tabs, keyboard-driven navigation and color themes. The previous
Crystal implementation lives in `old/` for reference only, it's not built.

## Build Commands

```sh
make                 # Release build: build/release/batata
make debug           # Development build with ASan/UBSan: build/debug/batata (defines BT_DEVELOPMENT)
make run             # Run the debug build from the source tree (compiles the GSettings schema into build/)
make test            # Core unit tests, no display needed
make BUILD=debug test  # Core unit tests with sanitizers
make test-gnome      # GNOME frontend smoke test (tests/gnome/smoke-test.c), uses xvfb-run when available
make install         # Honors PREFIX and DESTDIR
make post-install    # Icon cache, GSettings schemas, desktop database
```

Build outputs go to `build/$(BUILD)/`, `BUILD` defaults to `release`.

## Architecture

Strict two layer split, so the app can get a non-GTK frontend (macOS is planned):

- `src/core/` — portable core, **plain C11 + libc only, never include GLib/GTK here**. The Makefile compiles it
  without pkg-config flags into `libbatata-core.a`, so violations fail to build.
  - `bt-tiling.[ch]` — the tiling model: a tree of splits whose leaves are stacks of items, plus an MRU chain of
    stacks starting at the current one. Items are opaque `BtTileItem` handles with `user_data` pointing to the
    frontend view. Operations may leave overlapped items visible for animations; `bt_tiling_settle()` hides them.
    Detached nodes are freed by an internal mark & sweep at the end of each public operation.
  - `bt-cycler`, `bt-geometry`, `bt-theme` (+ `bt-json`), `bt-text`, `bt-config.h` (app ID and settings keys).
- `src/gnome/` — GNOME frontend, one GObject class per file, `bt_`/`Bt` prefix.
  - `bt-desktop.c` is the view of a `BtTiling`: after each model operation it syncs item state to `BtItem`
    widgets (`sync_items`), animates positions with `AdwTimedAnimation` and calls `bt_tiling_settle` when done.
    It also implements `GListModel` (items in MRU order) for the Ctrl+Tab switcher.
  - Widget templates (`*.ui`), `style.css`, icons and `shortcuts-dialog.ui` are compiled into a GResource
    (`batata.gresource.xml`); `AdwApplication` auto loads style.css, icons and the shortcuts dialog from
    `/io/github/hugopl/Batata`.
  - Shortcuts that must win over the terminal use capture-phase `GtkShortcutController`s.
- `tests/test-*.c` — core tests using the tiny harness in `tests/bt-test.h`. Tiling tests compare
  `bt_tiling_dump_list()`/`bt_tiling_dump_tree()` output; call `bt_tiling_settle()` after layout changes to
  mimic disabled animations.
- `data/` — desktop files, metainfo, GSettings schema (`io.github.hugopl.Batata`), app icon and themes (pairs
  of `<name>-dark.json`/`<name>-light.json`).
- `gnome-shell-extension/` — the GNOME Shell extension for the drop down terminal (JavaScript).

## Key Conventions

- GNOME C style: 2 spaces, GNU-style braces, space before call parentheses, `g_autoptr`/`g_autofree`.
- Keep the number of stack colors in `src/gnome/style.css` equal to `BT_TILING_N_COLORS`.
- Application IDs: `io.github.hugopl.Batata`, and `io.github.hugopl.Batata.Dropdown` for `--dropdown`.
