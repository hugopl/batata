# Changelog
All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Changed
- Batata was rewritten in C, the Crystal version is kept in the `old/` directory for reference.
- The code is split in a portable core (plain C11, no GLib/GTK) with the tiling model and themes, and a GNOME
  frontend (GTK4, libadwaita and VTE), so other frontends (e.g. macOS) can reuse the core.
- libadwaita >= 1.8 is now required; the keyboard shortcuts window is now an `AdwShortcutsDialog` (Ctrl+?).
- The terminal exiting is the one removed, before the current terminal was removed instead.
- Closing the last tab closes the window.
- Themes can also be installed per user at `~/.local/share/batata/themes`.

### Added
- Ctrl+Shift+Tab cycles terminals in reverse order.
- Font chooser only lists monospace fonts.
- AppStream metainfo file.
- Drop down (Quake style) terminal mode on GNOME Shell/Wayland, toggled by F12 using the new Batata GNOME Shell extension.
- Ask to enable the Batata GNOME Shell extension at start when it is installed but disabled.

## [0.2.3] - 2025-09-05

### Fixed
- Fix compilation with newer Harfbuzz.

## [0.2.2] - 2025-01-30
### Fixed
- Unmaximized terminal before removal.
- Let crystal 1.15 formatter happy.

## [0.2.1] - 2024-11-28

### Fixed
- New terminals preserve current working directory.

## [0.2.0] - 2024-10-22

### Added
- Auto recognize URIs in terminal and let them clickable.

## [0.1.0] - 2024-10-08

### Added

- Terminal stacks.
- Easy tile your terminal stacks.
- Move terminals between tiled terminal stacks.
- Move focus between terminals with Ctrl+Tab or Alt+Arrow.
- Hyperlinks in terminals.
- Tabs of terminal stacks.
- Dark/light theme aware.
- Few tilix compatible themes.
- GTK4/Adwaita 1.6 UI.

