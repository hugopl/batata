# Batata Makefile
#
#   make                  Release build (build/release/batata)
#   make debug            Development build (build/debug/batata), with sanitizers
#   make run              Run the development build from the source tree
#   make test             Run the portable core unit tests (no display needed)
#   make test-gnome       Run the GNOME frontend smoke test (uses xvfb-run when available)
#   make install          Install system-wide (honors PREFIX and DESTDIR)
#   make post-install     Update icon cache and compile GSettings schemas
#   make install-extension  Install only the GNOME Shell extension for the current user
#   make clean
#
# Source layout, see README.md for details:
#
#   src/core   Portable core: plain C11 + libc, no GLib/GTK. Tiling model, themes, texts.
#   src/gnome  GNOME frontend: GTK4, libadwaita and VTE.
#   tests      Unit tests for the portable core.

.PHONY: all build debug run test test-gnome install post-install install-extension uninstall clean flatpak check-deps

PREFIX     ?= /usr
BINDIR     ?= $(PREFIX)/bin
DATADIR    ?= $(PREFIX)/share
PKGDATADIR ?= $(DATADIR)/batata

BUILD      ?= release
BUILDDIR   := build/$(BUILD)

CC         ?= cc
PKG_CONFIG ?= pkg-config

APP_ID           := io.github.hugopl.Batata
EXTENSION_UUID   := batata@hugopl.github.io
EXTENSION_FILES  := gnome-shell-extension/metadata.json gnome-shell-extension/extension.js
USER_EXTENSION_DIR := $(HOME)/.local/share/gnome-shell/extensions/$(EXTENSION_UUID)

BASE_VERSION := 0.2.3
GIT_HASH     := $(shell git rev-parse --short HEAD 2>/dev/null)
VERSION      ?= $(BASE_VERSION)$(if $(GIT_HASH),+$(GIT_HASH))

# Minimum dependency versions
GTK_MIN_VERSION := 4.12
ADW_MIN_VERSION := 1.8
VTE_MIN_VERSION := 0.78
GNOME_PKGS      := gtk4 libadwaita-1 vte-2.91-gtk4

WARNINGS := -Wall -Wextra -Wno-unused-parameter -Wmissing-prototypes -Wstrict-prototypes -Wshadow \
            -Wformat=2 -Wno-format-nonliteral -Wimplicit-fallthrough -Wnull-dereference

ifeq ($(BUILD),debug)
  OPT_CFLAGS  := -O0 -g3 -fno-omit-frame-pointer -fsanitize=address,undefined
  OPT_LDFLAGS := -fsanitize=address,undefined
  MODE_DEFS   := -DBT_DEVELOPMENT -DBT_SOURCE_THEMES_DIR=\"$(CURDIR)/data/themes\"
else
  OPT_CFLAGS  := -O2 -g
  OPT_LDFLAGS := -Wl,--as-needed
  MODE_DEFS   := -DG_DISABLE_CAST_CHECKS
endif

comma := ,
ifeq ($(shell uname -s),Darwin)
  OPT_LDFLAGS := $(filter-out -Wl$(comma)--as-needed,$(OPT_LDFLAGS))
endif

BASE_CFLAGS := -std=c11 -D_POSIX_C_SOURCE=200809L -MMD -MP $(WARNINGS) $(OPT_CFLAGS) $(CFLAGS)

# Portable core: no pkg-config dependencies on purpose, this keeps GLib/GTK out of it.
CORE_SRCS  := $(wildcard src/core/*.c)
CORE_OBJS  := $(CORE_SRCS:src/core/%.c=$(BUILDDIR)/core/%.o)
CORE_LIB   := $(BUILDDIR)/libbatata-core.a
CORE_CFLAGS := $(BASE_CFLAGS) -Isrc/core

# GNOME frontend
GNOME_SRCS   := $(wildcard src/gnome/*.c)
GNOME_OBJS   := $(GNOME_SRCS:src/gnome/%.c=$(BUILDDIR)/gnome/%.o) $(BUILDDIR)/gnome/resources.o
GNOME_CFLAGS  = $(BASE_CFLAGS) -D_GNU_SOURCE -Isrc/core -Isrc/gnome -I$(BUILDDIR)/gnome \
                $(shell $(PKG_CONFIG) --cflags $(GNOME_PKGS)) \
                -DG_LOG_DOMAIN=\"Batata\" -DBT_VERSION=\"$(VERSION)\" -DBT_PKGDATADIR=\"$(PKGDATADIR)\" \
                -DGLIB_VERSION_MIN_REQUIRED=GLIB_VERSION_2_76 \
                -DADW_VERSION_MIN_REQUIRED=ADW_VERSION_1_8 \
                -DGDK_VERSION_MIN_REQUIRED=GDK_VERSION_4_12 \
                $(MODE_DEFS)
GNOME_LIBS    = $(shell $(PKG_CONFIG) --libs $(GNOME_PKGS)) -lm

RESOURCES_XML := src/gnome/batata.gresource.xml
RESOURCES_DEPS = $(shell glib-compile-resources --sourcedir=src/gnome --sourcedir=. --generate-dependencies $(RESOURCES_XML))

# Tests
TEST_SRCS := $(wildcard tests/test-*.c)
TEST_BINS := $(TEST_SRCS:tests/%.c=$(BUILDDIR)/tests/%)

BIN := $(BUILDDIR)/batata

all: build

build: check-deps $(BIN)

debug:
	@$(MAKE) --no-print-directory BUILD=debug build

check-deps:
	@$(PKG_CONFIG) --atleast-version=$(GTK_MIN_VERSION) gtk4 || \
	  { echo "GTK >= $(GTK_MIN_VERSION) is required"; exit 1; }
	@$(PKG_CONFIG) --atleast-version=$(ADW_MIN_VERSION) libadwaita-1 || \
	  { echo "libadwaita >= $(ADW_MIN_VERSION) is required"; exit 1; }
	@$(PKG_CONFIG) --atleast-version=$(VTE_MIN_VERSION) vte-2.91-gtk4 || \
	  { echo "VTE (GTK4) >= $(VTE_MIN_VERSION) is required"; exit 1; }

$(BIN): $(GNOME_OBJS) $(CORE_LIB)
	$(CC) -o $@ $(GNOME_OBJS) $(CORE_LIB) $(OPT_LDFLAGS) $(LDFLAGS) $(GNOME_LIBS)

$(CORE_LIB): $(CORE_OBJS)
	$(AR) rcs $@ $^

$(BUILDDIR)/core/%.o: src/core/%.c | $(BUILDDIR)/core
	$(CC) $(CORE_CFLAGS) -c $< -o $@

$(BUILDDIR)/gnome/%.o: src/gnome/%.c $(BUILDDIR)/gnome/resources.h | $(BUILDDIR)/gnome
	$(CC) $(GNOME_CFLAGS) -c $< -o $@

$(BUILDDIR)/gnome/resources.c: $(RESOURCES_XML) $(RESOURCES_DEPS) | $(BUILDDIR)/gnome
	glib-compile-resources --sourcedir=src/gnome --sourcedir=. --generate-source --target=$@ $<

$(BUILDDIR)/gnome/resources.h: $(RESOURCES_XML) $(RESOURCES_DEPS) | $(BUILDDIR)/gnome
	glib-compile-resources --sourcedir=src/gnome --sourcedir=. --generate-header --target=$@ $<

$(BUILDDIR)/gnome/resources.o: $(BUILDDIR)/gnome/resources.c
	$(CC) $(filter-out $(WARNINGS),$(GNOME_CFLAGS)) -c $< -o $@

$(BUILDDIR)/core $(BUILDDIR)/gnome $(BUILDDIR)/tests $(BUILDDIR)/schemas:
	@mkdir -p $@

# Tests only link the portable core, so they don't need a display.
test: $(TEST_BINS)
	@set -e; for test in $(TEST_BINS); do echo "== $$test"; $$test; done

$(BUILDDIR)/tests/%: tests/%.c $(CORE_LIB) | $(BUILDDIR)/tests
	$(CC) $(CORE_CFLAGS) -Itests -DBT_THEMES_SOURCE_DIR=\"$(CURDIR)/data/themes\" $< $(CORE_LIB) \
	  $(OPT_LDFLAGS) $(LDFLAGS) -lm -o $@

# GNOME frontend smoke test, links all frontend objects but main.o.
GNOME_TEST_BIN := $(BUILDDIR)/tests/smoke-test
XVFB_RUN       := $(shell command -v xvfb-run 2>/dev/null)

test-gnome: check-deps $(GNOME_TEST_BIN) $(BUILDDIR)/schemas/gschemas.compiled
	GSETTINGS_SCHEMA_DIR=$(BUILDDIR)/schemas GSK_RENDERER=cairo NO_AT_BRIDGE=1 ASAN_OPTIONS=detect_leaks=0 \
	  $(if $(XVFB_RUN),$(XVFB_RUN) -a) $(GNOME_TEST_BIN)

$(GNOME_TEST_BIN): tests/gnome/smoke-test.c $(filter-out $(BUILDDIR)/gnome/main.o,$(GNOME_OBJS)) $(CORE_LIB) \
                   | $(BUILDDIR)/tests
	$(CC) $(GNOME_CFLAGS) $< $(filter-out $(BUILDDIR)/gnome/main.o,$(GNOME_OBJS)) $(CORE_LIB) \
	  $(OPT_LDFLAGS) $(LDFLAGS) $(GNOME_LIBS) -o $@

# Runs the development build without installing it.
$(BUILDDIR)/schemas/gschemas.compiled: data/$(APP_ID).gschema.xml | $(BUILDDIR)/schemas
	cp $< $(BUILDDIR)/schemas/
	glib-compile-schemas --strict $(BUILDDIR)/schemas

run:
	@$(MAKE) --no-print-directory BUILD=debug build build/debug/schemas/gschemas.compiled
	GSETTINGS_SCHEMA_DIR=build/debug/schemas ASAN_OPTIONS=detect_leaks=0 build/debug/batata $(ARGS)

install: build
	install -D -m 0755 $(BIN) $(DESTDIR)$(BINDIR)/batata
	install -D -m 0644 data/$(APP_ID).desktop $(DESTDIR)$(DATADIR)/applications/$(APP_ID).desktop
	install -D -m 0644 data/$(APP_ID).Dropdown.desktop $(DESTDIR)$(DATADIR)/applications/$(APP_ID).Dropdown.desktop
	install -D -m 0644 data/$(APP_ID).metainfo.xml $(DESTDIR)$(DATADIR)/metainfo/$(APP_ID).metainfo.xml
	install -D -m 0644 data/icons/hicolor/scalable/apps/$(APP_ID).svg \
	  $(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/$(APP_ID).svg
	install -D -m 0644 data/$(APP_ID).gschema.xml $(DESTDIR)$(DATADIR)/glib-2.0/schemas/$(APP_ID).gschema.xml
	install -d $(DESTDIR)$(PKGDATADIR)/themes
	install -m 0644 data/themes/*.json $(DESTDIR)$(PKGDATADIR)/themes
	# GNOME Shell extension for the drop down terminal
	install -d $(DESTDIR)$(DATADIR)/gnome-shell/extensions/$(EXTENSION_UUID)
	install -m 0644 $(EXTENSION_FILES) $(DESTDIR)$(DATADIR)/gnome-shell/extensions/$(EXTENSION_UUID)
	install -D -m 0644 LICENSE $(DESTDIR)$(DATADIR)/licenses/batata/LICENSE
	install -D -m 0644 CHANGELOG.md $(DESTDIR)$(DATADIR)/doc/batata/CHANGELOG.md

post-install:
	gtk4-update-icon-cache --ignore-theme-index $(DESTDIR)$(DATADIR)/icons/hicolor
	glib-compile-schemas $(DESTDIR)$(DATADIR)/glib-2.0/schemas
	-update-desktop-database $(DESTDIR)$(DATADIR)/applications

# Installs the GNOME Shell extension just for the current user, useful during development.
install-extension:
	install -d $(USER_EXTENSION_DIR)/schemas
	install -m 0644 $(EXTENSION_FILES) $(USER_EXTENSION_DIR)
	install -m 0644 data/$(APP_ID).gschema.xml $(USER_EXTENSION_DIR)/schemas/$(APP_ID).gschema.xml
	glib-compile-schemas $(USER_EXTENSION_DIR)/schemas

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/batata
	rm -f $(DESTDIR)$(DATADIR)/applications/$(APP_ID).desktop
	rm -f $(DESTDIR)$(DATADIR)/applications/$(APP_ID).Dropdown.desktop
	rm -f $(DESTDIR)$(DATADIR)/metainfo/$(APP_ID).metainfo.xml
	rm -f $(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/$(APP_ID).svg
	rm -f $(DESTDIR)$(DATADIR)/glib-2.0/schemas/$(APP_ID).gschema.xml
	rm -rf $(DESTDIR)$(DATADIR)/gnome-shell/extensions/$(EXTENSION_UUID)
	rm -rf $(DESTDIR)$(PKGDATADIR)
	rm -rf $(DESTDIR)$(DATADIR)/licenses/batata
	rm -rf $(DESTDIR)$(DATADIR)/doc/batata

flatpak:
	flatpak-builder --force-clean --user --install --install-deps-from=flathub build/flatpak build-aux/$(APP_ID).json

clean:
	rm -rf build

-include $(CORE_OBJS:.o=.d) $(GNOME_OBJS:.o=.d)
