# Installing MT Dark KDE

© Mayanktaker Computers & Web Development | https://mayanktaker.com

Part of the [MT Dark KDE](README.md) suite. Everything here is user-local except the
Qt Widgets style plugin, which must go into the system Qt plugin path.

## Quick start

### Prerequisites

For building the Qt Widgets style plugin and running verification checks, ensure the required toolchain and libraries are installed:

- **Fedora**:
  ```bash
  sudo dnf install -y cmake extra-cmake-modules gcc-c++ qt6-qtbase-devel libxml2 python3-pillow python3-numpy
  ```
- **Arch Linux**:
  ```bash
  sudo pacman -S --needed cmake extra-cmake-modules gcc qt6-base libxml2 python-pillow python-numpy
  ```
- **Ubuntu / Kubuntu** (24.04+; verified on Kubuntu 26.10 — Plasma 6.7.5, Qt 6.11.2, the current working host):
  ```bash
  sudo apt-get install -y cmake pkg-config g++ qt6-base-dev libgl1-mesa-dev libqt6svg6 libxml2-utils python3-numpy python3-pillow
  ```
  `pkg-config` is required by the `Makefile` (`Qt6Widgets` flags and `moc`), `libgl1-mesa-dev` supplies the `libGLX`/`libOpenGL` link targets `Qt6::Gui` asks for, and `libqt6svg6` is the runtime qsvg image plugin the decoration probe renders through (no Svg headers needed). `extra-cmake-modules` is not needed — the plugin's `CMakeLists.txt` has no ECM dependency. `kpackagetool6` (KF 6.29.0) comes with the Plasma desktop, so `make check-kpackages` runs here instead of printing the skip the Ubuntu CI image shows.

---

### Quick Installation (Automated via Make)

The repository provides automated recipes in the `Makefile` to install all data packages user-locally and apply any variant to your running Plasma session:

```bash
# Clone the repository
git clone https://github.com/Mayanktaker/MT-Nightshift-KDE.git
cd MT-Nightshift-KDE

# Install and apply the default MT Nightshift look
make apply

# Or switch directly to any variant
make apply-dayshift       # Applies MT Dayshift
make apply-nord-night     # Applies MT Nord Night
make apply-nord-day       # Applies MT Nord Day
make apply-one-dark-pro   # Applies MT One Dark Pro

# Switch without re-running the suite (the apply targets above run it first)
make select VARIANT=nord-day

# Add an accent preset on top of a variant (Qt/KDE palette; Plasma Style and
# decoration keep the variant). Presets: nightshift/amber, dayshift/teal, nord-night/frost.
make select VARIANT=nightshift ACCENT=amber
```

`make select` also installs the generated **Konsole colour schemes**
(`~/.local/share/konsole/MT-*.colorscheme`) — pick one per profile under
Konsole → Edit Profile → Appearance. It sets the system widget style to `MTNightshift`
and yields exactly the audited palette: it clears a custom accent colour (with a
note — set one again afterwards if you want it), pins `AccentColorFromWallpaper=false` and
re-applies the scheme, because Plasma 6.7's `plasma-apply-lookandfeel` only takes the colour
scheme name from a Global Theme. It then points GTK 3/4 applications at the Breeze GTK theme
matching the variant's light or dark side (`gtk-apply`; `make gtk-restore` puts the previous
`settings.ini` files back).

### GTK applications

Firefox, Chrome and Flatpak apps follow GTK, not Plasma. The suite edits two keys in
`~/.config/gtk-3.0/settings.ini` and `gtk-4.0/settings.ini` — `gtk-theme-name`
(`Breeze` or `Breeze-Dark`, from the `breeze-gtk-theme` package) and
`gtk-application-prefer-dark-theme` — and leaves everything KDE's own GTK integration wrote
in place. A pristine copy is kept under `~/.local/state/mt-dark-kde/gtk-backup-<date>/`.
A full CSS theme in the suite's palette is not shipped: breeze-gtk is a KDE project under
its own licences and is used as installed, never copied.

### Day/night auto-switch (optional)

```bash
make auto-theme-install                               # 07:30 dayshift, 19:00 nightshift
make auto-theme-install DAY_TIME=08:00 NIGHT_VARIANT=nord-night
make auto-theme-uninstall
```

Two systemd **user** timers run `make select` in the checkout you installed from — the script warns
when that is a linked worktree, which will not outlive its branch; they fire only while you are logged in.

### Lock screen, splash and SDDM

On Plasma 6.7 the lock screen follows the Plasma Style (no Look-and-Feel package can
theme it), there is no start-up splash to theme, and SDDM themes are system-wide
(`/usr/share/sddm/themes`, root to install). The suite therefore ships neither; a
palette-matched SDDM theme remains an open item in `PLAN.md`.

#### Installing the C++ Qt Widgets Style Plugin (required for the full theme)

The Qt plugin is built locally and installed into the path reported by `qtpaths6 --query QT_INSTALL_PLUGINS`. Installing the plugin and its KStyle metadata requires root permissions:

```bash
# Build and install the Qt Widgets style plugin
make style-install
```

`make style-install` builds the plugin, asks for your password once (`sudo -A` routes the prompt through `ksshaskpass`, so it works from a script too), installs it into the Qt plugin path and validates the installed `.so` against the build. `make apply` and `make select` **refuse to run without it** and then set the system widget style to `MTNightshift`, so every Qt Widgets application wears the theme — restart a running app to pick it up. `make style-uninstall` removes the plugin; Qt apps fall back to Breeze. Release tarballs contain the theme assets only; do not copy a plugin binary from another Qt build or distribution — including between the Fedora target and the Kubuntu working host, which share Qt 6.11.2 but not a Qt build — because Qt plugin ABI compatibility must match the host.

To revert cleanly:

```bash
make uninstall        # removes the five user-local theme packages
make style-uninstall  # removes the system-wide Qt plugin and its metadata (sudo)
```

---

### Manual / User-Local Installation

If you prefer installing components manually without the `Makefile`:

1. **Aurorae Window Decorations**:
   ```bash
   install -d ~/.local/share/aurorae/themes/
   cp -r themes/aurorae/* ~/.local/share/aurorae/themes/
   ```

2. **Global Color Schemes**:
   ```bash
   install -d ~/.local/share/color-schemes/
   cp color-schemes/*.colors ~/.local/share/color-schemes/
   ```

3. **Plasma Desktop Themes**:
   ```bash
   install -d ~/.local/share/plasma/desktoptheme/
   for style in mt-nightshift mt-dayshift mt-nord-night mt-nord-day mt-one-dark-pro; do
       cp -r themes/$style ~/.local/share/plasma/desktoptheme/
   done
   ```

4. **Global Theme (Look-and-Feel Packages)**:
   ```bash
   for pkg in mt-nightshift-global mt-dayshift-global mt-nord-night-global mt-nord-day-global mt-one-dark-pro-global; do
       kpackagetool6 --type Plasma/LookAndFeel -i themes/$pkg || \
       kpackagetool6 --type Plasma/LookAndFeel -u themes/$pkg
   done
   ```

5. **Activate via Command Line**:
   ```bash
   # Select the Global Look-and-Feel package
   plasma-apply-lookandfeel -a com.mayanktaker.mt-nightshift.desktop

   # Set optimal frame contrast and reconfigure KWin
   kwriteconfig6 --file kdeglobals --group KDE --key frameContrast 0.05
   gdbus call --session --dest org.kde.KWin --object-path /KWin --method org.kde.KWin.reconfigure
   ```

---

### Distributable Packages (KDE Store & Standalone Releases)

Build distributable `.tar.gz` archives for all five variants in `dist/`:

```bash
make package
```

This creates:
- **Complete Suite Tarballs**: `dist/MT-<Variant>-v1.7.1.tar.gz` (contains Look-and-Feel, desktop theme, Aurorae decoration, color scheme, all four matching wallpapers, and a standalone `install.sh` script). The Qt plugin is intentionally excluded and must be built or installed with `make style-install` on the target Qt 6 environment.
- **KDE Store Look-and-Feel Packages**: `dist/com.mayanktaker.<style>.desktop-1.7.1.tar.gz`.
- **KDE Store Aurorae Decoration Packages**: `dist/aurorae-<decoration>-1.7.1.tar.gz`.
- **`SHA256SUMS`**: the checksum manifest for every archive above.

Archive names come from the version in the shipped `metadata.json` / `metadata.desktop`
files, not from a literal in the packaging script, so a release cannot be cut whose
archive names disagree with the metadata inside them.

#### Cutting a release

```bash
make release-check      # check + package, then prints the exact tag commands
```

Run it immediately before tagging. The release workflow (`.github/workflows/release.yml`)
only discovers a version mismatch **after** the tag is public, so `release-check` is the
gate that catches it locally:

```bash
git tag -a v<version> -m "MT Dark KDE <version>"
git push && git push origin v<version>
```

The tag builds the archives, verifies them, and attaches them with `SHA256SUMS` to the
GitHub Release.

---
