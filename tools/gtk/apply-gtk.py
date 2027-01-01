#!/usr/bin/env python3
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
"""Points GTK 3 and 4 applications at the Breeze GTK theme matching an MT Dark variant.

Usage: apply-gtk.py <variant>            edit ~/.config/gtk-{3,4}.0/settings.ini
       apply-gtk.py <variant> --check DIR  write into DIR instead and verify it parses
       apply-gtk.py --restore             put the previous files back

Only the two keys the theme owns are edited — gtk-theme-name and
gtk-application-prefer-dark-theme — so everything KDE's own GTK integration wrote
(modules, decoration layout, DPI, icons, fonts) stays as it is. When a settings.ini
did not exist, the icon theme, font and cursor are filled in from kdeglobals so the
file is complete. Previous files are copied to
~/.local/state/mt-dark-kde/gtk-backup-<date>/ before anything is written. The Breeze
GTK theme is used as an installed dependency, never copied: breeze-gtk is a KDE
project under its own per-file licences, and this suite is LGPL-2.0-or-later.
"""

from __future__ import annotations

import configparser
import datetime
import os
import shutil
import subprocess
import sys
from pathlib import Path

VARIANTS = {
    "nightshift": "Breeze-Dark", "dayshift": "Breeze", "nord-night": "Breeze-Dark",
    "nord-day": "Breeze", "one-dark-pro": "Breeze-Dark",
}
# GTK settings directories relative to $XDG_CONFIG_HOME (default ~/.config).
GTK_DIRS = ("gtk-3.0", "gtk-4.0")


def config_home() -> Path:
    value = os.environ.get("XDG_CONFIG_HOME")
    return Path(value).expanduser() if value else Path.home() / ".config"
# Keys filled in only when the tool creates a settings.ini from scratch.
FALLBACKS = {"gtk-icon-theme-name": "breeze", "gtk-font-name": "Noto Sans 10",
             "gtk-cursor-theme-name": "breeze_cursors", "gtk-cursor-theme-size": "24"}


# One kdeglobals value, or the fallback when the session does not provide it.
def kde_value(group: str, key: str, fallback: str, session: bool) -> str:
    if not session:
        return fallback
    try:
        value = subprocess.run(["kreadconfig6", "--file", "kdeglobals", "--group", group, "--key", key],
                               capture_output=True, text=True, check=False).stdout.strip()
    except OSError:
        value = ""
    return value or fallback


# KDE stores fonts as "Noto Sans,10,-1,5,50,0"; GTK wants "Noto Sans 10".
def gtk_font(kde_font: str) -> str:
    parts = kde_font.split(",")
    return f"{parts[0]} {parts[1]}" if len(parts) >= 2 else kde_font


# Rewrites the owned keys of one settings.ini, creating the file when absent. An
# existing file is edited line by line so everything KDE wrote keeps its bytes.
def apply_file(path: Path, theme: str, dark: bool, session: bool) -> str:
    owned = {"gtk-theme-name": theme, "gtk-application-prefer-dark-theme": "true" if dark else "false"}
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        values = dict(owned)
        values["gtk-icon-theme-name"] = kde_value("Icons", "Theme", FALLBACKS["gtk-icon-theme-name"], session)
        values["gtk-font-name"] = gtk_font(kde_value("General", "font", "Noto Sans,10,-1,5,50,0", session))
        values["gtk-cursor-theme-name"] = kde_value("KDE", "cursorTheme", FALLBACKS["gtk-cursor-theme-name"], session)
        values["gtk-cursor-theme-size"] = kde_value("KDE", "cursorSize", FALLBACKS["gtk-cursor-theme-size"], session)
        path.write_text("[Settings]\n" + "".join(f"{key}={value}\n" for key, value in values.items()), encoding="utf-8")
        return f"created {path}: {theme}, prefer-dark={dark}"
    lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
    before, in_settings, seen, output, had_section = {}, False, set(), [], False
    for line in lines:
        stripped = line.strip()
        if stripped.startswith("["):
            if in_settings and len(seen) < len(owned):
                output.extend(f"{key}={value}\n" for key, value in owned.items() if key not in seen)
            in_settings = stripped == "[Settings]"
            had_section = had_section or in_settings
        elif in_settings and "=" in stripped:
            key = stripped.split("=", 1)[0].strip()
            if key in owned:
                before[key] = stripped.split("=", 1)[1].strip()
                line = f"{key}={owned[key]}\n"
                seen.add(key)
        output.append(line)
    if not had_section:
        # GTK needs the section header; without one the edit would be a silent no-op.
        output.append("[Settings]\n")
        in_settings = True
    if in_settings and len(seen) < len(owned):
        output.extend(f"{key}={value}\n" for key, value in owned.items() if key not in seen)
    # Atomic: a crash mid-write must not leave a half-written live config behind.
    temporary = path.with_suffix(".ini.tmp")
    temporary.write_text("".join(output), encoding="utf-8")
    os.replace(temporary, path)
    kind = 'edited' if had_section else 'added [Settings] to'
    return f"{kind} {path}: {before.get('gtk-theme-name', '-') or 'unset'} -> {theme}, prefer-dark={dark}"


# Verifies a --check directory holds parseable files carrying the expected keys.
def verify(directory: Path, theme: str, dark: bool) -> None:
    for name in GTK_DIRS:
        parser = configparser.ConfigParser(interpolation=None)
        parser.optionxform = str
        parser.read(directory / name / "settings.ini", encoding="utf-8")
        settings = parser["Settings"]
        assert settings["gtk-theme-name"] == theme, settings["gtk-theme-name"]
        assert settings["gtk-application-prefer-dark-theme"] == ("true" if dark else "false")
        assert settings["gtk-icon-theme-name"] and settings["gtk-font-name"], "fresh file must be complete"
    print(f"  gtk {directory.name}: {theme}, prefer-dark={dark} OK")


def main(argv: list[str]) -> int:
    if "--restore" in argv:
        backups = sorted((Path.home() / ".local/state/mt-dark-kde").glob("gtk-backup-*"))
        if not backups:
            print("no GTK backup to restore")
            return 1
        latest = backups[-1]
        created = latest / "created.txt"
        tool_made = set(created.read_text(encoding="utf-8").split()) if created.exists() else set()
        for name in GTK_DIRS:
            target = config_home() / name / "settings.ini"
            saved = latest / name / "settings.ini"
            if saved.exists():
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(saved, target)
                print(f"restored {target}")
            elif name in tool_made and target.exists():
                # No previous file existed, so the right restoration is none: the
                # tool's own file is moved beside the backup rather than left in place.
                target.replace(latest / f"{name}-created-by-tool.ini")
                print(f"removed tool-created {target} (kept beside the backup)")
        return 0
    positional = [a for a in argv if not a.startswith("--")]
    if not positional or positional[0] not in VARIANTS:
        print("usage: apply-gtk.py <nightshift|dayshift|nord-night|nord-day|one-dark-pro> [--check DIR]  |  --restore", file=sys.stderr)
        return 2
    variant = positional[0]
    theme = VARIANTS[variant]
    dark = theme.endswith("Dark")
    if "--check" in argv:
        directory = Path(argv[argv.index("--check") + 1])
        for name in GTK_DIRS:
            print(apply_file(directory / name / "settings.ini", theme, dark, session=False))
        verify(directory, theme, dark)
        return 0
    stamp = datetime.date.today().isoformat()
    backup = Path.home() / ".local/state/mt-dark-kde" / f"gtk-backup-{stamp}"
    for name in GTK_DIRS:
        current = config_home() / name / "settings.ini"
        # The first run of the day keeps the pristine copy; later runs must not
        # overwrite it with an already edited file.
        if current.exists() and not (backup / name / "settings.ini").exists():
            backup.joinpath(name).mkdir(parents=True, exist_ok=True)
            shutil.copy2(current, backup / name / "settings.ini")
    made: list[str] = []
    for name in GTK_DIRS:
        target = config_home() / name / "settings.ini"
        if not target.exists():
            made.append(name)
        print(apply_file(target, theme, dark, session=True))
    if made:
        backup.mkdir(parents=True, exist_ok=True)
        (backup / "created.txt").write_text("\n".join(made) + "\n", encoding="utf-8")
    print(f"previous files kept in {backup}; undo with: make gtk-restore")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
