# Changelog
All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.3.0] - 2026-12-03

### Added
- Drop down (Quake style) terminal mode on GNOME Shell/Wayland, toggled by F12 using the new Batata GNOME Shell extension.
- Ask to enable the Batata GNOME Shell extension at start when it is installed but disabled.
- Show current working directory alongside terminal title.

### Fixed
- Fix random crash when GC finalizers deregister closures.
- Fix switcher crash when rotating with a single item.
- Fix stacked items all becoming selected during switcher preview.
- Fix stale terminal left visible when stacking a new pane item.
- Fix stale focus border on pane with stacked items after focus change.
- Fix focus navigation landing on wrong leaf in compound sibling panes.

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

