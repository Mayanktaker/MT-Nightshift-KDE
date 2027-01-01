© Mayanktaker Computers & Web Development | https://mayanktaker.com

# MT Dark KDE — modernization plan

Working list. Closed items and their evidence (measurements, captures, commands) live in
[`plan-archive.md`](plan-archive.md); they are moved there when they close so this file stays
the current state rather than the history.

## Steps

- [ ] **Two live checks need a human** (panel context menu + tooltip; the Dolphin path-bar
  focus ring). Everything they would confirm is already asserted offscreen, so these are a
  spot-check on the composited result, not the only evidence. The procedure is written out in
  `validation.md` §"Live spot-checks" so each takes seconds instead of guesswork.
  **Update 2027-01-01:** the pointer tooling now works on the Kubuntu host
  (`tools/live-check/`, udev rules installed, uinput ACL per boot). The menu surface
  measured live (six rows, inset separators, rounded corners) and the idle path-bar pill
  matched the style; the hover pill, the tooltip and the editable-ring pixels are the
  remaining seconds-long glances — see `validation.md` §"Live tooling and partial pass".
  **Why they are still open:** injected pointer events land but carry several pixels of
  accumulated error (fine for "somewhere in this window", not for a specific applet or a 24px
  menu button), and injected key events reach KWin's global shortcuts but not focused clients,
  so `Ctrl+L` and `Escape` are dropped. An automated screenshot-measurement tool was prototyped
  and **discarded**: corner radius cannot be read reliably from an antialiased capture with a
  shadow ring (the measured value carried a systematic bias larger than the difference between
  the 10px and 15px art it was meant to tell apart), and an instrument that is wrong in that
  direction is worse than a documented eyeball check. On the Kubuntu host (2026-12-31) `ydotool` is installed but `ydotoold` could not open `/dev/uinput` without a root grant, and the session auto-locked before the pointer stage, so both stay open.

## Five named variants (2026-11-17)

Five named looks are installed and selectable: `nightshift` (default), `dayshift`, `nord-night`, `nord-day` and `one-dark-pro`. `make apply VARIANT=<name>` selects one and `make verify-live VARIANT=<name>` checks it; `apply-dayshift`, `apply-nord-night`, `apply-nord-day` and `apply-one-dark-pro` are aliases. All theme packages and the Qt style plugin are 1.7.1, and the decoration's frame line and five buttons are generated from each variant's palette. Qt Widgets menus (including submenus), their hovered rows, hovered/pressed/checked tool buttons, and QQC2 Desktop Style list/sidebar delegate rows now use the same surface language as the field family (QMenu 15px, controls and windows 10px); Plasma QML popup/menu surfaces and the notification history remain KDE-controlled. The closed Nord, One Dark Pro and rounded-menu work, with its measurements and live capture paths, is in [`plan-archive.md`](plan-archive.md).

## Desktop Wallpapers (2026-11-17)

A complete 20-wallpaper abstract suite matching the exact palette blocks of all five looks is provided in `Wallpapers/` (Full HD 1920x1080, Dual-FHD 3840x1080 32:9, Dual-QHD 5120x1440 32:9, and 4K UHD 3840x2160). Managed by `tools/wallpapers/build-wallpapers.py` with JPEG source masters under `Wallpapers/sources/`, rebuildable via `make wallpapers` and verified by `make check`. Detailed prompts, resolutions and provenance are documented in [`Wallpapers/README.md`](Wallpapers/README.md).

## Chosen direction

Nightshift OLED is the selected mockup: dark, calm, and high-contrast without turning every surface pure black. Keep Breeze's blue identity, but use it selectively for focus, selection, and active controls. Favor opaque, solid surfaces and deliberate edges over gradients, blur, and glow.


## Baseline and scope


The baseline is the Fedora 45 target host's official KDE Plasma 6.8.2 assets: the complete shared `default/` Plasma Style asset folder, Breeze Dark's `breeze-dark/` metadata/palette, and the global `BreezeDark.colors` file. The Plasma Style inherits shared assets from `default/`; the copy is unmodified under `upstream/`.

This plan covers the Plasma desktop theme, global color scheme, Look-and-Feel manifest, Aurorae decoration and Qt Widgets style plugin. The style plugin is built against Qt 6.11.2 on both the Fedora target and the Kubuntu 26.10 working host and wraps the installed Breeze style; it requires system plugin installation to appear in the selector and must be rebuilt after incompatible Qt updates. Cursors and other Breeze components are not replaced.

## Audit follow-up (2026-11-19)

Closed from the improvement table:

- One version: the Qt style project reports the same version as the packages and `check-theme.py` plus the packaging gate assert it
  against the packages, so a plugin/package split cannot recur.
- The style source is split into `stylepainting`, `stylerecognition`, dispatch,
  controls, fields, items and indicators; no file carries the whole implementation.
- `make uninstall` and `make style-uninstall` close the lifecycle gap.
- Release installers are syntax-checked and executed in a throwaway home before
  archiving.
- `make check` validates all five Look-and-Feel packages with `kpackagetool6`, runs
  colour-math edge cases, and measures the shipped frame corners (panel 6px, dialog
  6px, popup 14px) instead of a regenerated sample. The panel/dialog documentation
  was corrected to match the shipped artwork; no outer geometry changed.
- CI gains a Fedora 45 job; tagging `v*` publishes the archives and `SHA256SUMS`.
- `CHANGELOG.md` records user-visible changes.

Still open: per-variant UI screenshots (five live apply/restart passes) and the
two pointer-dependent live checks listed above.

## Radius hierarchy (2026-11-20)

Closed: tooltips moved from the 6px tier to the 10px control tier, and both frame
generators now cover all five variants and their lookup slots (15 files each),
which previously left three variants unguarded. Generated assets are unchanged.

Open, with a stated reason rather than an oversight: **full-window dialogs and the
panel frame still ship Breeze's 6px band**, so containers there are sharper than
the 10px controls they hold. Raising them needs new 12px corner bodies, not a
slice resize, and both earlier attempts shipped visible defects (a chord across
the corner; a corner smaller than its border that KSvg stretched). The decision
recorded in `design.md` §6 is to keep 6px until that geometry can be regenerated
and reviewed live. The window was lowered from 15px to **10px** at the same time
and is no longer part of this gap: that turned out to be a *window* decision, not a
container one — the outer silhouette now matches every control, and the live capture
on a white and a dark background showed no square-corner or shadow artefact. What
remains open here is only the dialog/panel tier.

## Working host moved to Kubuntu 26.10 (2026-12-31)

Closed:

- The full `make check` suite passes on the Kubuntu 26.10 working host (Plasma 6.7.5,
  Qt 6.11.2, KF 6.29.0, CMake 4.3.4, GCC 15.3): all five decoration raster checks, the
  theme audit, 15 dialog frames, 15 applet backgrounds, 20 wallpapers, the five
  Look-and-Feel packages under `kpackagetool6` (which the Ubuntu CI image cannot run),
  the colour-math checks, and the style probe under all five schemes with the
  Breeze-dependent assertions enabled, because Breeze 6.7.5 is installed here as it is
  on the Fedora CI job. `INSTALL.md` carries the verified apt line; `AGENTS.md` records
  the host and its versions.
- The Fedora-configured `build/style/CMakeCache.txt` travelled with the checkout and kept
  `/usr/lib64/libGLX.so` and `/usr/lib64/libOpenGL.so` in its `OPENGL_*_LIBRARY` entries,
  so the plugin compiled but failed to link on Kubuntu until the stale tree was moved to
  `deleted_files_folders/2026-12-31-build-style-fedora-cache/` and `make style`
  reconfigured. `build/` is per-host, not only per-worktree.
- `make apply` now completes on a fresh account and without the optional system plugin:
  `apply-install` creates `~/.local/share/color-schemes/` (it never had; the Fedora host
  already owned the directory), and `verify-live` notes a missing system plugin instead of
  failing on it. Nord Night and then Dayshift were applied user-locally and
  `make verify-live` passed for both; Dayshift is the selected look on this host.
- A live 6.7.5 capture exists: under Nord Night the panel rendered `#2e3440` and the
  Aurorae header `#3b4252` in a pixel-measured capture (`plan-archive.md`), so the
  packages render on the older Plasma.

Open:

- `ydotool` is installed on the Kubuntu host (Ubuntu ships a user unit), but `ydotoold`
  cannot open `/dev/uinput` (`root:input`, no ACL) until a one-time root grant; the two
  pointer-dependent live spot-checks in `validation.md` wait on that. The service and udev
  notes in `AGENTS.md` remain Fedora's.
- Live Plasma here is **6.7.5**, older than the 6.8.2 baseline the suite inherits from, so
  a live review on this host exercises Breeze 6.7.5's fallback assets rather than the
  6.8.2 copy under `upstream/`. `org.kde.screensaver.SetActive false` does not release a
  fully locked 6.7.5 session, unlike the Fedora 6.8 host.

## Enhancements (2027-01-01)

Closed on the Kubuntu working host, every item with its own gate:

- **Alternate-row defect** (the item above, found 2026-12-31): fixed with the assertion
  written first — `CE_ItemViewItem` drops the `Alternate` feature while the pill owns the
  row, and the pill takes `Selection.BackgroundAlternate` from the active scheme file
  through the kdeglobals cascade. Red on the content route, green on all five schemes,
  and confirmed live (Nord Day odd row `#405A79`); evidence in `plan-archive.md`.
- **Hover floor 3.5:1** on Window and Button (`kOutlineContrast`, `HOVER_FLOOR`), with
  Dayshift, Nord Day and One Dark Pro re-toned (lowest 3.60). Ring colours now climb in
  HSV so they stay accent-blue; the focus-pill assertion reads ink from alpha and
  requires a third of the accent's blue margin (it had passed on three stray pixels).
- **No accent override**: the Global Themes declare the pins and `make select` enforces
  them (Plasma 6.7's `plasma-apply-lookandfeel` applies only `ColorScheme` from a defaults
  file, so the Makefile clears a custom accent, writes `AccentColorFromWallpaper=false`
  and re-applies the scheme); the audit asserts the declared pins, `verify-live` the live ones.
- **Accent presets**: `tools/accents/build-accents.py` derives Nightshift Amber, Dayshift
  Teal and Nord Night Frost with every floor enforced; `make select ACCENT=` applies one;
  drift-checked and audited.
- **GTK hookup**: `gtk-apply`/`gtk-restore` edit two `settings.ini` keys per variant
  (`Breeze`/`Breeze-Dark`), keep a pristine copy, and are wired into `select`; `check-gtk`
  proves the generation.
- **Day/night auto-switch**: `make select` (install + select + verify-live without the
  suite) and two systemd user timers (`make auto-theme-install` / `-uninstall`).
- **CI on the working distribution**: a Kubuntu 26.10 container job with Breeze and
  `kpackagetool6`, next to the Fedora target job.
- **`make apply` on a fresh account and without the optional plugin** (2026-12-31).

Open, with the reason:

- **SDDM theme and logout dialog artwork.** SDDM themes are system-wide (`/usr/share/sddm/themes`,
  root to install) and the logout dialog is `contents/logout` artwork — both are real
  artwork tasks, not config, and nothing ships them half-done. The lock screen already
  follows the Plasma Style; there is no splash in Plasma 6.
- **Full accent variants** (Plasma Style and decoration in the accent too) are the existing
  add-a-variant procedure; the presets cover the Qt/KDE palette only.
- **The two pointer spot-checks** above still wait on `/dev/uinput` access for `ydotoold`.
- **Dolphin 26.08's default view mode** is not settable through `[General] ViewMode` (ignored
  as int and as enum name); the alternate-row check uses a real `QTreeView` instead.

## Enhancement cycle 2 (2027-01-01)

From the 1.8.0 review table, this cycle attempts:

- [x] **Three more accent presets** (nightshift/teal, nord-day/rose, one-dark-pro/green) —
  generated, audited at the base floors, wired into `ACCENT=`.
- [x] **Konsole colour schemes for every scheme** (variants and presets) — generated,
  installed user-locally by `apply-install`, drift-checked in `make check`.
- [x] **Live-glance tools** — `tools/live-check/tooltip-sweep.sh` and `ring-check.sh` on
  top of `aim.sh`; they drive the real session and leave captures for the eyeball.
- [x] **Hover-pill investigation** — answered: a live Widgets QMenu paints through the
  style (style name verified, one 18%-ink hover cue observed), and the plasmashell QQC2
  menu paints separators/corners but its row hover was not captured before the popup
  closed itself. Offscreen, both menu-hover paths are asserted with exact tones. A
  reliable live capture needs a hand at the mouse — documented in `validation.md`.
- [x] **Accent wallpapers — deferred**: the wallpaper generator takes palette blocks
  per variant, but accent-tinted variants mean a design pass over the source masters
  and roughly 30 MB of new PNGs at four resolutions; a design decision, not a code one.
- [ ] **12px corner bodies for panels and dialogs — deferred with a recipe:**
  `round-panel-corners.py` already takes the radius (applet/panel side is a parameter),
  but `dialog-frame.py` builds its corners from the tooltip's 6px construction, so a
  12px dialog needs new 12px corner-body sources first; then design.md §6/§8, the
  `check-style.py` 6/6/14 assertions, `check-dpr2` and the light+dark live review all
  move together. Two earlier slice-resize attempts shipped defects, which is why this
  is a whole-session item, not a parameter flip.
- [x] **`make bump VERSION=x.y.z`** — one target edits every manifest and the plugin
  `project()` and verifies through `build-packages.py --version` (tested forward,
  backward and refused-empty).

Deferred, with reasons: per-variant screenshots (session time; the instruments now
exist), SDDM/logout artwork (needs artwork design and a root install path), Plasma 6.8
regression pass (the target has not moved yet).

