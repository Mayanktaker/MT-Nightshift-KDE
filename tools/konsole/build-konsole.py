#!/usr/bin/env python3
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
"""Generates Konsole colour schemes from the suite's KDE schemes.

Usage: build-konsole.py            write the schemes into konsole/ (tracked)
       build-konsole.py --check    fail if a tracked scheme is missing or drifted

Every color-schemes/MT-*.colors (variants and accent presets alike) becomes a Konsole
colorscheme: the background and ink come from the Window group, the eight terminal
colours from the theme's semantic roles (black = Window surface, red/green/yellow =
Negative/Positive/Neutral, blue = the Selection accent, magenta = Visited, cyan =
Link, white = the Header ink), and Intense/Faint steps are blended toward the ink or
the surface following the scheme's own polarity. Accent presets therefore tint the
terminal's blue the same way they tint the Qt palette.
"""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCHEMES = ROOT / "color-schemes"
OUT = ROOT / "konsole"


def luminance(rgb):
    def channel(value):
        value /= 255.0
        return value / 12.92 if value <= 0.03928 else ((value + 0.055) / 1.055) ** 2.4
    return 0.2126 * channel(rgb[0]) + 0.7152 * channel(rgb[1]) + 0.0722 * channel(rgb[2])


def blend(first, second, t):
    return tuple(round(a + (b - a) * t) for a, b in zip(first, second))


def parse(text):
    groups, current = {}, None
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("[") and line.endswith("]"):
            current = groups.setdefault(line[1:-1], {})
        elif "=" in line and not line.startswith("#") and current is not None:
            key, value = line.split("=", 1)
            current[key] = value
    return groups


def rgb(text, where=""):
    try:
        return tuple(int(v.strip()) for v in text.split(","))
    except ValueError:
        raise SystemExit(f"{where}: not an r,g,b value: {text!r}")


def scheme_files():
    return sorted(SCHEMES.glob("MT-*.colors"))


def render(path: Path) -> str:
    groups = parse(path.read_text(encoding="utf-8"))
    def role(group, key):
        try:
            return groups[group][key]
        except KeyError:
            raise SystemExit(f"{path.name}: missing [{group}] {key}")
    window = groups["Colors:Window"]
    bg = rgb(window["BackgroundNormal"])
    ink = rgb(window["ForegroundNormal"])
    dark = luminance(bg) < 0.5
    name = groups.get("General", {}).get("Name", path.stem)

    roles = {
        0: bg,
        1: rgb(role("Colors:Window", "ForegroundNegative")),
        2: rgb(role("Colors:Window", "ForegroundPositive")),
        3: rgb(role("Colors:Window", "ForegroundNeutral")),
        # Color4 is the Selection accent: the terminal blue is the theme accent
        # by design. On the amber and teal presets its contrast against the
        # Window background sits below the text floor (3.08-3.36:1) - the same
        # known accent exception as the Qt side, where the Selection fill is a
        # surface, not ink. Measured values live in validation.md.
        4: rgb(role("Colors:Selection", "BackgroundNormal")),
        5: rgb(role("Colors:Window", "ForegroundVisited")),
        6: rgb(role("Colors:View", "ForegroundLink")),
        7: rgb(role("Colors:Header", "ForegroundNormal")),
    }
    goal = (255, 255, 255) if dark else (0, 0, 0)
    lines = []
    lines += ["[Background]", f"Color={','.join(map(str, bg))}", ""]
    lines += ["[BackgroundIntense]", f"Color={','.join(map(str, blend(bg, ink, 0.12)))}", ""]
    lines += ["[BackgroundFaint]", f"Color={','.join(map(str, blend(bg, goal, 0.06)))}", ""]
    for index, tone in roles.items():
        lines += [f"[Color{index}]", f"Color={','.join(map(str, tone))}", ""]
        lines += [f"[Color{index}Intense]", f"Color={','.join(map(str, blend(tone, goal, 0.25)))}", ""]
        lines += [f"[Color{index}Faint]", f"Color={','.join(map(str, blend(tone, bg, 0.35)))}", ""]
    lines += ["[Foreground]", f"Color={','.join(map(str, ink))}", ""]
    lines += ["[ForegroundIntense]", f"Color={','.join(map(str, blend(ink, goal, 0.12)))}", ""]
    lines += ["[ForegroundFaint]", f"Color={','.join(map(str, blend(ink, bg, 0.45)))}", ""]
    lines += ["[General]", f"Description={name}", "Opacity=1", "Wallpaper="]
    return "\n".join(lines) + "\n"


def main(argv):
    check = "--check" in argv
    failures = 0
    if not check:
        OUT.mkdir(parents=True, exist_ok=True)
    for path in scheme_files():
        text = render(path)
        target = OUT / f"{path.stem}.colorscheme"
        if check:
            # The schemes are committed next to the generator (like the accent
            # presets); --check distinguishes a missing file from drifted content.
            if not target.exists():
                print(f"MISSING {target.name}: regenerate with tools/konsole/build-konsole.py")
                failures += 1
            elif target.read_text(encoding="utf-8") != text:
                print(f"DRIFT {target.name}: regenerate with tools/konsole/build-konsole.py")
                failures += 1
            else:
                print(f"  unchanged {target.name}")
        else:
            target.write_text(text, encoding="utf-8")
            print(f"wrote {target.relative_to(ROOT)}")
    if not check:
        print(f"{len(scheme_files())} Konsole colour schemes generated in build/konsole/")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))