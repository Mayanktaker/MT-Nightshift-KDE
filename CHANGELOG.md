# Changelog

User-visible changes to the MT Nightshift theme set. The full history is in
`git log`; this file records what someone installing or updating the theme
needs to know.

## Unreleased

### Added

- **Day/night auto-switch.** `make auto-theme-install` sets two systemd *user* timers
  (07:30 and 19:00 by default; `DAY_TIME`, `NIGHT_TIME`, `DAY_VARIANT`, `NIGHT_VARIANT`
  override them) that run the new fast `make select`, which installs and selects a
  variant without re-running the suite. `make auto-theme-uninstall` removes them.
- **GTK applications follow the variant.** `make select` and `make apply` now point
  GTK 3 and 4 (Firefox, Chrome, Flatpak apps) at the Breeze GTK theme matching the
  variant's light or dark side by editing two keys in `settings.ini`; everything KDE's
  own GTK integration wrote stays, the previous files are kept, and `make gtk-restore`
  puts them back. The Breeze GTK theme is used as installed, never copied.
- **CI runs on the working distribution too**: a Kubuntu 26.10 (Plasma 6.7.5) container
  job with Breeze and `kpackagetool6` present, next to the Fedora target job.

### Changed

- **Hover rings are a step stronger on every variant.** The floor rose from 3:1 to
  3.5:1 on both window and button surfaces: One Dark Pro and Nord Day measured 3.05
  and 3.31, too thin for a 1px antialiased hairline on HiDPI. Dayshift, Nord Day and
  One Dark Pro ship a lifted `DecorationHover`; the Qt style's hover ring follows.
- **Applying a variant now yields exactly the audited palette.** Each Global Theme
  pins "no accent override" (`AccentColor` empty, `AccentColorFromWallpaper=false`):
  a custom accent made Plasma rewrite the selection and focus tones, so the live
  pill was never the audited one. Set an accent *after* applying if you want one.

### Fixed

- **A selected alternate row showed no selection at all.** In a list with
  alternating rows, an odd row that was selected painted plain background instead
  of a pill: the base style's alternate-row band was repainted over it. Odd rows
  now wear the scheme's `Selection.BackgroundAlternate` — a darker step on
  Nightshift, Dayshift and Nord Day, a lighter one on Nord Night and One Dark Pro —
  which the style reads from the active scheme file because `QPalette` carries no
  such role. Found live on a session without a custom accent colour; the probe
  now renders both routes and a real tree with alternating rows.

- **`make apply` failed on a fresh user account.** The user-local install never
  created `~/.local/share/color-schemes/`, so the colour schemes could not be
  copied on a machine that had never had a scheme installed there (the Fedora
  development host already had the directory, which hid the gap). Every target
  directory is now created before anything is copied.
  directory is now created before anything is copied.
- **`make apply` could not finish without the optional Qt style plugin.** The live
  check treated a missing system plugin exactly like a stale one and failed, even
  though a user-local-only install is a supported setup. A missing plugin is now a
  note; an installed plugin that differs from the build still fails.
 
## 1.7.1

### Fixed

- **A disabled row or field could look enabled.** A disabled item view row that
  was still selected painted the full accent pill, and a disabled field with a
  stale hover flag drew a hover ring. Both now take their muted tone: the pill
  follows the Disabled palette group, and a disabled field short-circuits to the
  disabled tones before any focus or hover cue. A check box or radio chip that is
  both disabled and marked now steps toward the page tone instead of the
  near-black disabled Base, so it no longer lands on an arbitrary mid-grey.
- **A right-to-left progress or capacity meter filled from the wrong side.** The
  fill and its split ink now grow from the right edge under a right-to-left
  layout. A determinate bar whose minimum and maximum are both zero keeps the
  rounded pill instead of falling back to Breeze.
- **The 1px hairlines now stay crisp above 1x.** The half-pixel inset is placed
  half a *device* pixel from the edge, so at 1.25x and 1.5x the line covers whole
  device pixels rather than smearing over two; the probe renders at 2x to hold it.
- **Long push-button labels could clip.** The label inset is now one shared value
  that `sizeFromContents` reserves, so a button grows to fit its text.
- **The Dolphin-only rules now check the binary, not just an overridable name.**
  The Places-sidebar and dock-separator handling gate on the executable name
  (`dolphin`), so an unrelated program that merely renames itself can no longer
  trigger them.

### Changed

- **State changes fade instead of snapping.** Hover outlines, focus rings and
  pill selections blend over 120 ms, and are instant when the platform reports no
  widget animation.
- **Scroll-bar handles widen 2px under the pointer.** The 12px gutter is
  unchanged, so layout never moves; only the handle's margin closes.

### Added

- **The focus ring follows the input device.** A control clicked with the mouse
  no longer keeps a keyboard focus ring; one reached by Tab or a shortcut does.
  The style tracks the last device that moved focus through one application-wide
  event filter.

### Documentation

- The interior hairline strength comes from the decoration's `frame_line_contrast`
  token (Breeze's stock `frameContrast` of 0.2 versus the suite's 0.06), not from
  a value the Qt style reads; the earlier wording said otherwise.

## 1.7.0

### Fixed

- **Hover and focus rings were the same colour on four of the five variants.**
  Both derived from the accent with only a contrast target, so when the accent
  already cleared the focus target the two rings became identical and a hovered
  field was indistinguishable from a focused one. The hover cue is now the accent
  pulled toward the surface before its floor is applied, and the probe asserts the
  two rings differ.
- **Interior hairlines were drawn too strong.** Menus, tooltips, status strips and
  button rims carried a harder border than Plasma's own seams, the opposite of the
  documented "whispers rather than borders"; they now follow the shipped
  `frame_line_contrast` of 0.06.

### Changed

- One 10px radius for Qt control surfaces and their hover, pressed and focus
  states — fields, buttons, tabs, chips, menu rows and item rows. QMenu windows
  keep their 15px outer radius; panel and dialog frames are unchanged.
- **Outer window corners are now 10px**, matching every control, hover pill and
  tooltip instead of sitting 5px rounder than all of them. `Padding` is
  unchanged, so no compositor restart is needed on update.
- Fields, combo boxes and spin boxes show a quiet accent outline on hover and
  the stronger 1px ring on keyboard focus.
- Check and radio chips use the Button tone with a quiet hairline; disabled
  chips step toward the page tone, and keyboard focus is drawn on the chip.
- Short progress and capacity fills stay rounded bars instead of collapsing into
  a circle.
- Check and radio marks keep a clear margin from the chip edge.
- App tooltips use the 10px control radius instead of 6px, so they are no longer
  the sharpest rectangle on screen.

### Tooling

- The dialog and popup frame generators now cover all five variants and their
  lookup slots (15 files each), so the three previously unguarded variants can no
  longer drift. Generated output is unchanged.
- The decoration generator's documented trial overrides (`--padding`, `--radius`,
  `--peak`, `--arc`) work; they previously produced identical output because the
  geometry was captured at import. The padding/radius guard now applies to
  overrides too.

### Fixed

- Selected tab labels and checked tool button labels now use on-pill ink. They
  measured 1.5–2.7:1 against the accent fill on One Dark Pro, Nord Day, Nord
  Night and Dayshift; every variant now clears 4.86:1.
- Tabs have a hover state again: hover is a 13% step over the 7% idle surface,
  and the selected tab keeps the accent fill. The previous single tone made idle
  and hovered identical.
- Pressed and checked tool buttons now take a tonal fill instead of the full
  accent. Their symbolic icons are pre-rendered by the icon theme and cannot be
  recoloured, so the saturated fill left them at 2.2–2.3:1 on three variants;
  text and icon now measure 4.7–9.9:1.
- Menu separators are inset, so they no longer cut across the menu's rounded
  corner.
- Progress labels stay readable on both the fill and the groove side.
- A disabled checked tool button no longer paints a full accent pill.
- Item-view focus rings no longer wrap non-list widget labels in a capsule.
- The colour-blend helper clamps its weight, so an out-of-range value can no
  longer produce an invalid colour that paints nothing.
- The window corner border no longer draws a 2px line that stepped down to 1px
  where the corner arc met the straight edge. The corner arc is reinforced with
  a second coverage pass on the same 1px band, which keeps the border continuous
  without making it thicker; the drawn band is now asserted to stay 1px wide.

### Tooling

- The Qt style sources are split into focused units, and the plugin version is
  asserted against the shipped packages.
- `make uninstall` removes the user-local packages; `make style-uninstall`
  removes the system plugin and its metadata.
- Every release installer is syntax-checked and executed in a throwaway home
  before it is archived.
- `make check` validates all Look-and-Feel packages with `kpackagetool6` when it
  is available and runs colour-math unit checks.
- CI runs the suite on Fedora 45 as well as Ubuntu; tagging `v*` publishes the
  archives and `SHA256SUMS` to a GitHub Release.
- The shipped frame corners are measured directly (6px panel and dialog, 14px
  popup) instead of a regenerated sample.

## 1.6.1

- Five palette variants: Nightshift, Dayshift, Nord Night, Nord Day and One Dark
  Pro, sharing one decoration geometry and one palette-driven Qt style.
- 20 matching abstract wallpapers across Full HD, dual-FHD, dual-QHD and 4K.
- KDE Store packages plus complete-suite tarballs with a `SHA256SUMS` manifest.
- Rounded Qt menus, tabs, status strips and item-view rows.
