# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
#
# Entry points for the theme. `make check` is what CI and the pre-commit hook run;
# `make apply` is the full user-local install-and-select sequence, including the
# two steps Plasma does not persist for us (frameContrast and the decoration
# borders KWin caches until it restarts).

SHELL := /bin/bash
PYTHON := python3
# sudo has no TTY from a script or an agent session; -A routes the password
# prompt through an askpass helper instead (a GUI dialog on a KDE desktop).
SUDO_ASKPASS ?= /usr/bin/ksshaskpass
SUDO := sudo -A

# Named variants: one row per look. `make apply VARIANT=nord-day` selects it,
# `make apply-dayshift` and friends are aliases over the same variable.
VARIANT ?= nightshift
VARIANTS := nightshift dayshift nord-night nord-day one-dark-pro
nightshift_STYLE := mt-nightshift
nightshift_SCHEME := MT-Nightshift
nightshift_DECORATION := __aurorae__svg__MTNightshift
dayshift_STYLE := mt-dayshift
dayshift_SCHEME := MT-Dayshift
dayshift_DECORATION := __aurorae__svg__MTDayshift
nord-night_STYLE := mt-nord-night
nord-night_SCHEME := MT-Nord-Night
nord-night_DECORATION := __aurorae__svg__MTNordNight
nord-day_STYLE := mt-nord-day
nord-day_SCHEME := MT-Nord-Day
nord-day_DECORATION := __aurorae__svg__MTNordDay
one-dark-pro_STYLE := mt-one-dark-pro
one-dark-pro_SCHEME := MT-One-Dark-Pro
one-dark-pro_DECORATION := __aurorae__svg__MTOneDarkPro

ifeq ($(filter $(VARIANT),$(VARIANTS)),)
  $(error unknown VARIANT '$(VARIANT)'; use one of: $(VARIANTS))
endif

LIVE_STYLE := $($(VARIANT)_STYLE)
LIVE_SCHEME := $($(VARIANT)_SCHEME)
LIVE_DECORATION := $($(VARIANT)_DECORATION)
# The LAF package id is derived, so a style rename cannot leave it behind.
LIVE_LAF := com.mayanktaker.$(LIVE_STYLE).desktop

# Optional accent preset (tools/accents/build-accents.py): applied after the
# variant's own scheme, it re-colours the Qt/KDE palette while the Plasma Style
# and decoration keep the base variant. `make select VARIANT=nightshift ACCENT=amber`.
ACCENT ?=
nightshift_amber_ACCENT_SCHEME := MT-Nightshift-Amber
nightshift_teal_ACCENT_SCHEME := MT-Nightshift-Teal
dayshift_teal_ACCENT_SCHEME := MT-Dayshift-Teal
nord-night_frost_ACCENT_SCHEME := MT-Nord-Night-Frost
nord-day_rose_ACCENT_SCHEME := MT-Nord-Day-Rose
one-dark-pro_green_ACCENT_SCHEME := MT-One-Dark-Pro-Green
ifneq ($(ACCENT),)
  LIVE_ACCENT_SCHEME := $($(VARIANT)_$(ACCENT)_ACCENT_SCHEME)
  ifeq ($(LIVE_ACCENT_SCHEME),)
    $(error unknown ACCENT '$(ACCENT)' for $(VARIANT); presets: nightshift/amber+teal, dayshift/teal, nord-night/frost, nord-day/rose, one-dark-pro/green)
  endif
endif
# The scheme verify-live expects and the deploy step copies: the preset when one is selected.
want_scheme := $(if $(ACCENT),$(LIVE_ACCENT_SCHEME),$(LIVE_SCHEME))

AURORAE_DIR := $(HOME)/.local/share/aurorae/themes
DESKTHEME_DIR := $(HOME)/.local/share/plasma/desktoptheme
LF_DIR := $(HOME)/.local/share/plasma/look-and-feel
PROBE_CACHE := $(or $(XDG_CACHE_HOME),$(HOME)/.cache)/mt-nightshift-probe
KONSOLE_DIR := $(HOME)/.local/share/konsole
MOC := $(shell pkg-config --variable=libexecdir Qt6Core)/moc
QT_CFLAGS := $(shell pkg-config --cflags Qt6Widgets)
QT_LIBS := $(shell pkg-config --libs Qt6Widgets)
QT_PLUGIN_DIR := $(shell qtpaths6 --query QT_INSTALL_PLUGINS 2>/dev/null)
QT_INSTALL_PREFIX := $(shell qtpaths6 --query QT_INSTALL_PREFIX 2>/dev/null)
KSTYLE_THEME_DIR := $(QT_INSTALL_PREFIX)/share/kstyle/themes

.PHONY: all decoration check check-style check-dpr2 check-kpackages check-math style style-preview wallpapers package release-check tag bump pre-commit-summary apply select apply-dayshift apply-nord-night apply-nord-day apply-one-dark-pro apply-install uninstall style-install style-uninstall verify-live auto-theme-install auto-theme-uninstall gtk-apply gtk-restore check-gtk clean

all: check

# Regenerate all five registered variants from PARAMS (the SVGs are build artefacts).
decoration:
	python3 tools/decoration-probe/build-decoration.py --all
	@for f in themes/aurorae/*/decoration.svg; do xmllint --noout "$$f" || exit 1; done

# Generate all wallpapers across the five variants from source masters.
wallpapers:
	./tools/wallpapers/build-wallpapers.py

# Build distributable tarballs for KDE Store and user releases in dist/
package:
	./tools/packaging/build-packages.py
	./tools/packaging/build-packages.py --check

# Pre-tag gate: everything `package` proves, plus the checks a release must not
# skip. Run this before `git tag`, so version drift is caught locally instead of
# in the release workflow, which only learns about it after the tag is public.
release-check: check
	@$(MAKE) --no-print-directory package
	@echo
	@echo "release-check passed. Version: $$(./tools/packaging/build-packages.py --version)"
	@echo "Next: make tag"

# Bump the suite version in every manifest and the plugin project() in one step;
# `build-packages.py` re-reads the manifests, so a partial edit fails the target.
# Usage: make bump VERSION=1.9.0
bump:
	@test -n "$(VERSION)" || { echo "usage: make bump VERSION=x.y.z"; exit 1; }
	@echo "$(VERSION)" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$$' || { echo "VERSION must be x.y.z"; exit 1; }
	@old=$$(./tools/packaging/build-packages.py --version); \
	[ -n "$$old" ] || { echo "manifests disagree; fix the versions first"; exit 1; }; \
	[ "$$old" != "$(VERSION)" ] || { echo "already at $(VERSION)"; exit 1; }; \
	for f in themes/mt-*/metadata.json themes/aurorae/*/metadata.desktop \
			application-style/CMakeLists.txt; do \
		sed -i "s/$$old/$(VERSION)/g" "$$f"; \
	done; \
	new=$$(./tools/packaging/build-packages.py --version); \
	[ "$$new" = "$(VERSION)" ] || { echo "bump failed: manifests report $$new"; exit 1; }; \
	echo "bumped $$old -> $$new; next: update CHANGELOG.md, then make release-check"

# Tag the current commit, but only from a clean tree on the default branch, and
# only after release-check has proved the packages. Doing this by hand is what
# lets an untagged-but-broken or dirty release reach GitHub.
tag:
	@branch=$$(git rev-parse --abbrev-ref HEAD); \
	default=$$(git remote show origin 2>/dev/null | sed -n 's/.*HEAD branch: //p'); \
	[ -n "$$default" ] || default=main; \
	[ "$$branch" = "$$default" ] || { \
		echo "refusing to tag from '$$branch' (default branch is '$$default')" >&2; exit 1; }
	@[ -z "$$(git status --porcelain)" ] || { \
		echo "refusing to tag a dirty tree; commit or stash first" >&2; \
		git status --short >&2; exit 1; }
	@version=$$(./tools/packaging/build-packages.py --version); \
	git rev-parse -q --verify "refs/tags/v$$version" >/dev/null && { \
		echo "tag v$$version already exists" >&2; exit 1; } || true
	@$(MAKE) --no-print-directory release-check >/dev/null || { \
		echo "release-check failed; not tagging" >&2; exit 1; }
	@version=$$(./tools/packaging/build-packages.py --version); \
	git tag -a "v$$version" -m "MT Dark KDE $$version"; \
	echo "tagged v$$version — push it with:"; \
	echo "  git push && git push origin v$$version"

# Run the same gates the pre-commit hook runs, on demand. The hook only fires on
# a commit and only runs the decoration checks when artwork is staged; this runs
# everything, so a commit is never the first time you learn about a failure.
pre-commit-summary:
	@python3 tools/theme-audit/check-theme.py --quiet
	@python3 tools/decoration-probe/build-decoration.py --check
	@python3 tools/decoration-probe/check-buttons.py --quiet
	@for svg in themes/aurorae/MT*/decoration.svg; do \
		out=$$(./tools/decoration-probe/check-decoration.py --quiet "$$svg") || exit 1; \
		printf '  %-14s %s\n' "$$(basename "$$(dirname "$$svg")")" \
		"$${out#decoration.svg ok  }"; \
	done

# Fail if the committed SVG drifted from its generator, the raster invariants
# broke, or the rendered field family regressed.
check:
	python3 tools/decoration-probe/build-decoration.py --check
	python3 tools/decoration-probe/check-buttons.py
	./tools/decoration-probe/check-decoration.py
	./tools/decoration-probe/check-decoration.py themes/aurorae/MTDayshift/decoration.svg
	./tools/decoration-probe/check-decoration.py themes/aurorae/MTNordNight/decoration.svg
	./tools/decoration-probe/check-decoration.py themes/aurorae/MTNordDay/decoration.svg
	./tools/decoration-probe/check-decoration.py themes/aurorae/MTOneDarkPro/decoration.svg
	@for f in themes/aurorae/*/*.svg; do xmllint --noout "$$f" || exit 1; done
	./tools/theme-audit/check-theme.py
	python3 tools/accents/build-accents.py --check
	python3 tools/konsole/build-konsole.py --check
	./tools/plasma-theme/dialog-frame.py --check
	./tools/plasma-theme/applet-background.py --check
	./tools/wallpapers/build-wallpapers.py --check
	$(MAKE) check-kpackages
	$(MAKE) check-math
	$(MAKE) check-style
	$(MAKE) check-gtk
	@echo "all theme checks passed"

# Install every Look-and-Feel package into a throwaway XDG_DATA_HOME, which is
# the check kpackagetool6 performs on a real system. The skip is explicit so CI
# on an image without kpackagetool6 cannot look like a pass.
check-kpackages:
	@if ! command -v kpackagetool6 >/dev/null 2>&1; then \
		echo "kpackagetool6 not installed; Look-and-Feel validation skipped"; \
		exit 0; \
	fi; \
	tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	for package in mt-nightshift-global mt-dayshift-global mt-nord-night-global \
			mt-nord-day-global mt-one-dark-pro-global; do \
		XDG_DATA_HOME="$$tmp" kpackagetool6 --type Plasma/LookAndFeel \
			-i "themes/$$package" >/dev/null || { \
			echo "FAIL: kpackagetool6 rejected $$package"; exit 1; }; \
	done; \
	for id in com.mayanktaker.mt-nightshift.desktop com.mayanktaker.mt-dayshift.desktop \
			com.mayanktaker.mt-nord-night.desktop com.mayanktaker.mt-nord-day.desktop \
			com.mayanktaker.mt-one-dark-pro.desktop; do \
		test -f "$$tmp/plasma/look-and-feel/$$id/metadata.json" || { \
			echo "FAIL: $$id not installed"; exit 1; }; \
	done; \
	echo "5 Look-and-Feel packages install cleanly"

# Colour-math unit checks over the shared helpers, independent of rendering.
check-math:
	@mkdir -p build/style-probe
	g++ -fPIC -std=c++17 -O2 $(QT_CFLAGS) -Iapplication-style/src \
		tools/style-probe/check-math.cpp application-style/src/stylepainting.cpp \
		application-style/src/transitions.cpp \
		-o build/style-probe/check-math $(QT_LIBS)
	QT_QPA_PLATFORM=offscreen ./build/style-probe/check-math

# Render the field family under the built style offscreen once per scheme and
# assert the pill language, the 1px ring, the free-space meter and the 12px
# scroll-bar gutter against that scheme's reference tones (SCHEMES in
# tools/style-probe/check-style.py). GitHub Actions sets GITHUB_ACTIONS=true,
# which passes --ci and skips the two Breeze-dependent assertions; a local run
# keeps them, whatever CI the shell happens to export.
# The active scheme file is not refreshed by plasma-apply-lookandfeel once it
# exists, so apply reinstalls it explicitly before selecting the theme.
SCHEME_DIR := $(HOME)/.local/share/color-schemes
STYLE_CHECK_ARGS := $(if $(GITHUB_ACTIONS),--ci,)
STYLE_SCHEMES := MT-Nightshift MT-Dayshift MT-Nord-Night MT-Nord-Day MT-One-Dark-Pro

check-style: style
	@mkdir -p build/style-probe
	$(MOC) tools/style-probe/status-card-widget.h -o build/style-probe/moc-status-card.cpp
	g++ -fPIC -std=c++17 -O2 $(QT_CFLAGS) -Itools/style-probe -Iapplication-style/src \
		tools/style-probe/render-fields.cpp build/style-probe/moc-status-card.cpp \
		-o build/style-probe/render-fields $(QT_LIBS)
	@set -e; for scheme in $(STYLE_SCHEMES); do \
		mkdir -p build/style-probe/out-$$scheme; \
		QT_QPA_PLATFORM=offscreen ./build/style-probe/render-fields MTNightshift \
			build/style-probe/out-$$scheme color-schemes/$$scheme.colors \
			$(CURDIR)/build/style/mtnightshiftstyle.so >/dev/null; \
		python3 tools/style-probe/check-style.py build/style-probe/out-$$scheme \
			$(STYLE_CHECK_ARGS) --scheme $$scheme; \
	done

# The corner border is reinforced by a second pass on the same 1px band because a 1px annulus only
# reaches ~half coverage per pixel at 45 degrees on a 1x display. At 2x the same
# line covers nearly every device pixel, so 1px is correct there — this target
# proves the artwork still holds on HiDPI with the 1px arc it should use.
check-dpr2:
	@mkdir -p build
	python3 tools/decoration-probe/build-decoration.py --arc 1.0 build/decoration-dpr2.svg
	./tools/decoration-probe/check-decoration.py --scale 2 build/decoration-dpr2.svg

# Build the Qt Widgets style plugin. Both the plugin and its .themerc need root to
# install (Qt has no user-local style path on this host), hence the separate target.
style:
	cmake -S application-style -B build/style -DCMAKE_BUILD_TYPE=Release
	cmake --build build/style -j4
	@echo "built build/style/mtnightshiftstyle.so"

# Run any app against the freshly built plugin without touching /usr: Qt reads
# plugins from QT_PLUGIN_PATH, and this lays out the <root>/styles/<name>.so tree it
# expects. Usage: make style-preview APP=dolphin
style-preview: style
	@mkdir -p build/style-preview/styles
	@ln -sfn "$(CURDIR)/build/style/mtnightshiftstyle.so" build/style-preview/styles/mtnightshiftstyle.so
	QT_PLUGIN_PATH="$(CURDIR)/build/style-preview" QT_STYLE_OVERRIDE=MTNightshift $(or $(APP),dolphin) &
	@echo "launched $(or $(APP),dolphin) with the freshly built plugin"

# Requires sudo: installs the plugin where QStyleFactory finds it and the display
# name where KStyle reads it. Relaunch apps afterwards; the running ones keep the
# style they started with.
style-install: style
	@test -n "$(QT_PLUGIN_DIR)" || { echo "FAIL qtpaths6 did not report QT_INSTALL_PLUGINS"; exit 1; }
	@test -n "$(QT_INSTALL_PREFIX)" || { echo "FAIL qtpaths6 did not report QT_INSTALL_PREFIX"; exit 1; }
	$(SUDO) install -d "$(QT_PLUGIN_DIR)/styles" "$(KSTYLE_THEME_DIR)"
	$(SUDO) install -m 755 build/style/mtnightshiftstyle.so "$(QT_PLUGIN_DIR)/styles/mtnightshiftstyle.so"
	$(SUDO) install -m 644 application-style/kstyle/themes/mtnightshift.themerc "$(KSTYLE_THEME_DIR)/mtnightshift.themerc"
	cmp -s build/style/mtnightshiftstyle.so "$(QT_PLUGIN_DIR)/styles/mtnightshiftstyle.so"
	@echo "installed; Qt plugin: $(QT_PLUGIN_DIR)/styles; KStyle metadata: $(KSTYLE_THEME_DIR)"

# Install into user-local KDE paths and select VARIANT's theme in the running
# session, after the full suite. All five variants stay installed; only the
# selection moves.
apply: check select
	@echo "$(VARIANT) applied; restart the session to pick up any Padding* change"

# Install and select without re-running the suite: a variant change during testing
# and the day/night timers (auto-theme-install) go through here. Includes the two
# steps Plasma does not persist for us (frameContrast and KWin's cached Padding*).
select: apply-install
	@test -f "$(QT_PLUGIN_DIR)/styles/mtnightshiftstyle.so" || { \
		echo "FAIL the MTNightshift Qt Widgets style is required for the full theme and is not installed"; \
		echo "     install it with:  make style-install   # builds, then one sudo password prompt"; \
		exit 1; }
	plasma-apply-lookandfeel -a $(LIVE_LAF)
	kwriteconfig6 --file kdeglobals --group KDE --key widgetStyle MTNightshift
	@accent=$$(kreadconfig6 --file kdeglobals --group General --key AccentColor --default none); \
	[ "$$accent" = none ] || echo "note: cleared custom AccentColor $$accent so the audited palette applies; set one again afterwards if you want it"; \
	kwriteconfig6 --file kdeglobals --group General --key AccentColor --delete; \
	kwriteconfig6 --file kdeglobals --group General --key AccentColorFromWallpaper false
	plasma-apply-colorscheme $(want_scheme)
	$(MAKE) gtk-apply VARIANT=$(VARIANT)
	kwriteconfig6 --file kdeglobals --group KDE --key frameContrast 0.05
	gdbus call --session --dest org.kde.KWin --object-path /KWin --method org.kde.KWin.reconfigure
	$(MAKE) verify-live VARIANT=$(VARIANT)

# GTK hookup: Firefox, Chrome and Flatpak apps follow the Breeze GTK theme that matches
# the variant's light or dark side (tools/gtk/apply-gtk.py edits two keys, keeps a
# backup). check-gtk proves the file generation without a session.
gtk-apply:
	$(PYTHON) tools/gtk/apply-gtk.py $(VARIANT)

gtk-restore:
	$(PYTHON) tools/gtk/apply-gtk.py --restore

check-gtk:
	$(PYTHON) tools/gtk/apply-gtk.py nightshift --check build/gtk-check/nightshift
	$(PYTHON) tools/gtk/apply-gtk.py dayshift --check build/gtk-check/dayshift

# Day/night auto-switch: two systemd user timers run `make select` for a light
# variant in the morning and a dark one in the evening (tools/auto-theme). Times
# and variants are overrideable: make auto-theme-install DAY_TIME=08:00 NIGHT_VARIANT=nord-night
AUTO_THEME_DIR := tools/auto-theme
auto-theme-install:
	$(AUTO_THEME_DIR)/install.sh "$(CURDIR)" "$(or $(DAY_TIME),07:30)" "$(or $(NIGHT_TIME),19:00)" \
		"$(or $(DAY_VARIANT),dayshift)" "$(or $(NIGHT_VARIANT),nightshift)"

auto-theme-uninstall:
	$(AUTO_THEME_DIR)/uninstall.sh

# Thin aliases: the lookup table above is the only place a mapping is spelled out.
apply-dayshift:
	@$(MAKE) apply VARIANT=dayshift

apply-nord-night:
	@$(MAKE) apply VARIANT=nord-night

apply-nord-day:
	@$(MAKE) apply VARIANT=nord-day

apply-one-dark-pro:
	@$(MAKE) apply VARIANT=one-dark-pro

# Values Plasma and KWin keep in user config rather than in the packages, plus the
# deployed copies. `make check` cannot see any of this: plasma-apply-lookandfeel
# resets [KDE] frameContrast on every run, and a stale system plugin or theme
# directory keeps rendering the previous build. Run after apply/apply-install.
verify-live:
	@bad=0; \
	seam=$$(kreadconfig6 --file kdeglobals --group KDE --key frameContrast --default none); \
	[ "$$seam" = "0.05" ] || { echo "FAIL [KDE] frameContrast=$$seam, want 0.05 (make apply)"; bad=1; }; \
	scheme=$$(kreadconfig6 --file kdeglobals --group General --key ColorScheme --default none); \
	[ "$$scheme" = "$(want_scheme)" ] || { echo "FAIL active scheme=$$scheme, want $(want_scheme)"; bad=1; }; \
	accent=$$(kreadconfig6 --file kdeglobals --group General --key AccentColor --default none); \
	[ "$$accent" = none ] || { echo "FAIL custom AccentColor=$$accent overrides the audited palette (make select clears it)"; bad=1; }; \
	[ "$$(kreadconfig6 --file kdeglobals --group General --key AccentColorFromWallpaper --default unset)" = false ] || { echo "FAIL AccentColorFromWallpaper is not false"; bad=1; }; \
	style=$$(kreadconfig6 --file plasmarc --group Theme --key name --default none); \
	[ "$$style" = "$(LIVE_STYLE)" ] || { echo "FAIL Plasma Style=$$style, want $(LIVE_STYLE)"; bad=1; }; \
	decoration=$$(kreadconfig6 --file kwinrc --group org.kde.kdecoration2 --key theme --default none); \
	[ "$$decoration" = "$(LIVE_DECORATION)" ] || { echo "FAIL decoration=$$decoration, want $(LIVE_DECORATION)"; bad=1; }; \
	cmp -s color-schemes/$(want_scheme).colors $(SCHEME_DIR)/$(want_scheme).colors || { echo "FAIL installed scheme differs from the repo (make apply-install)"; bad=1; }; \
	diff -r themes/$(LIVE_STYLE) $(DESKTHEME_DIR)/$(LIVE_STYLE) >/dev/null || { echo "FAIL installed Plasma Style differs from the repo (make apply-install)"; bad=1; }; \
	plugin_dir="$$(qtpaths6 --query QT_INSTALL_PLUGINS 2>/dev/null)/styles"; \
	[ -f "$$plugin_dir/mtnightshiftstyle.so" ] || { echo "FAIL system Qt style plugin missing — required for the full theme (make style-install)"; bad=1; }; \
	cmp -s build/style/mtnightshiftstyle.so "$$plugin_dir/mtnightshiftstyle.so" || { echo "FAIL system plugin differs from build/style (make style-install)"; bad=1; }; \
	[ "$$(kreadconfig6 --file kdeglobals --group KDE --key widgetStyle --default none)" = MTNightshift ] || { echo "FAIL widgetStyle is not MTNightshift (make select)"; bad=1; }; \
	[ $$bad -eq 0 ] && echo "live session matches the theme"

# Install every variant package user-locally without changing the selection.
apply-install:
	# Every target directory is created here: on a fresh account none of them
	# exist yet, and `install` refuses a missing directory as "not a directory".
	install -d $(SCHEME_DIR) $(AURORAE_DIR)/MTNightshift $(AURORAE_DIR)/MTDayshift \
		$(AURORAE_DIR)/MTNordNight $(AURORAE_DIR)/MTNordDay $(AURORAE_DIR)/MTOneDarkPro
	install -m 644 themes/aurorae/MTNightshift/* $(AURORAE_DIR)/MTNightshift/
	install -m 644 themes/aurorae/MTDayshift/* $(AURORAE_DIR)/MTDayshift/
	install -m 644 themes/aurorae/MTNordNight/* $(AURORAE_DIR)/MTNordNight/
	install -m 644 themes/aurorae/MTNordDay/* $(AURORAE_DIR)/MTNordDay/
	install -m 644 themes/aurorae/MTOneDarkPro/* $(AURORAE_DIR)/MTOneDarkPro/
	# Every scheme in the repo, presets included; an explicit list missed new files once.
	install -m 644 color-schemes/*.colors $(SCHEME_DIR)/
	# Konsole colour schemes: generated from every scheme (variants and presets);
	# pick one per profile under Konsole > Edit Profile > Appearance.
	install -d $(KONSOLE_DIR)
	install -m 644 konsole/*.colorscheme $(KONSOLE_DIR)/
	# Copied whole, never a file list: an explicit list silently missed new slots
	# twice (the palette, then widgets/background).
	@set -e; for style in mt-nightshift mt-dayshift mt-nord-night mt-nord-day \
			mt-one-dark-pro; do \
		install -d $(DESKTHEME_DIR)/$$style; \
		cp -r themes/$$style/. $(DESKTHEME_DIR)/$$style/; \
	done
	@set -e; for package in mt-nightshift-global mt-dayshift-global \
			mt-nord-night-global mt-nord-day-global mt-one-dark-pro-global; do \
		id=com.mayanktaker.$${package%-global}.desktop; \
		if kpackagetool6 --type Plasma/LookAndFeel --list 2>/dev/null | grep -qx "$$id"; then \
			kpackagetool6 --type Plasma/LookAndFeel -u themes/$$package; \
		else \
			kpackagetool6 --type Plasma/LookAndFeel -i themes/$$package; \
		fi; \
	done

# Remove every package apply-install placed in the user's home. The active
# selection is left alone; Plasma falls back to Breeze the next time it starts.
uninstall:
	@test -n "$(HOME)" || { echo "FAIL HOME is not set"; exit 1; }
	@set -e; for style in mt-nightshift mt-dayshift mt-nord-night mt-nord-day \
			mt-one-dark-pro; do rm -rf -- "$(DESKTHEME_DIR)/$$style"; done
	@for f in color-schemes/*.colors; do rm -f -- "$(SCHEME_DIR)/$$(basename $$f)"; done
	@for f in color-schemes/MT-*.colors; do rm -f -- "$(KONSOLE_DIR)/$$(basename $${f%.colors}).colorscheme"; done
	@set -e; for theme in MTNightshift MTDayshift MTNordNight MTNordDay \
			MTOneDarkPro; do rm -rf -- "$(AURORAE_DIR)/$$theme"; done
	@set -e; for laf in com.mayanktaker.mt-nightshift.desktop \
			com.mayanktaker.mt-dayshift.desktop \
			com.mayanktaker.mt-nord-night.desktop \
			com.mayanktaker.mt-nord-day.desktop \
			com.mayanktaker.mt-one-dark-pro.desktop; do \
		if command -v kpackagetool6 >/dev/null 2>&1; then \
			kpackagetool6 --type Plasma/LookAndFeel -r "$$laf" >/dev/null 2>&1 || true; \
		fi; \
		rm -rf -- "$(LF_DIR)/$$laf"; \
	done
	@echo "removed the MT user-local packages; select Breeze in System Settings to switch back"

# Remove the system-wide Qt style plugin and its metadata (requires sudo).
style-uninstall:
	@test -n "$(QT_PLUGIN_DIR)" || { echo "FAIL qtpaths6 did not report QT_INSTALL_PLUGINS"; exit 1; }
	@test -n "$(QT_INSTALL_PREFIX)" || { echo "FAIL qtpaths6 did not report QT_INSTALL_PREFIX"; exit 1; }
	$(SUDO) rm -f -- "$(QT_PLUGIN_DIR)/styles/mtnightshiftstyle.so" "$(KSTYLE_THEME_DIR)/mtnightshift.themerc"
	@echo "removed the MTNightshift Qt style plugin; restart Qt apps"

# Drop the cached probe binary and built distribution packages.
clean:
	rm -rf $(PROBE_CACHE) dist
