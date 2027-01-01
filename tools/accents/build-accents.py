#!/usr/bin/env python3
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
"""Generates accent-preset colour schemes from a base variant plus one accent.

Usage: build-accents.py            write color-schemes/MT-<Variant>-<Accent>.colors
       build-accents.py --check    fail if a committed preset drifted from its derivation

A preset keeps every group of its base scheme and re-derives only the accent's
roles, with the suite's floors enforced rather than assumed: the selection fill is
darkened or lightened until the scheme's own selection foregrounds clear 4.66:1 on
it, the alternate selection takes one more step, focus rings clear 5.0:1 and hover
rings 3.5:1 on their own surface (hover is the accent muted 45% toward the surface
first, exactly as the Qt style mutes it), and link text clears 4.66:1 on both
backgrounds of its group. An accent that cannot meet a floor is rejected with the
numbers, so a preset can never ship below the base scheme's accessibility.

Scope: the preset changes the Qt and KDE palette. The Plasma Style and the window
decoration keep the base variant's artwork; a full accent variant is the existing
"add a variant" procedure (README, PLAN.md).
"""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCHEMES = ROOT / "color-schemes"

# variant -> (scheme stem, display name); accent -> display name
BASES = {"nightshift": ("MT-Nightshift", "MT Nightshift"), "dayshift": ("MT-Dayshift", "MT Dayshift"),
         "nord-night": ("MT-Nord-Night", "MT Nord Night"), "nord-day": ("MT-Nord-Day", "MT Nord Day"),
         "one-dark-pro": ("MT-One-Dark-Pro", "MT One Dark Pro")}
ACCENTS = {"amber": "Amber", "teal": "Teal", "frost": "Frost", "rose": "Rose", "green": "Green"}
PRESETS = {  # (variant, accent) -> accent hex
    ("nightshift", "teal"): "#1f9e8e",
    ("nightshift", "amber"): "#e0a458",
    ("dayshift", "teal"): "#0f8a8a",
    ("nord-night", "frost"): "#8fbcbb",
    ("nord-day", "rose"): "#c26480",
    ("one-dark-pro", "green"): "#98c379",
}

FLOOR_TEXT = 4.66  # design.md §9
FLOOR_FOCUS = 5.0  # kFocusContrast
FLOOR_HOVER = 3.5  # kOutlineContrast
FLOOR_SELECTION = 3.0  # selection fill against Window (design.md §9)
HOVER_MUTE = 0.45  # kHoverMute


# ---- colour maths (WCAG 2.1 relative luminance; the audit uses the same) ----
def luminance(rgb: tuple[int, int, int]) -> float:
    def channel(value: int) -> float:
        value /= 255.0
        return value / 12.92 if value <= 0.03928 else ((value + 0.055) / 1.055) ** 2.4
    return 0.2126 * channel(rgb[0]) + 0.7152 * channel(rgb[1]) + 0.0722 * channel(rgb[2])


def contrast(first: tuple[int, int, int], second: tuple[int, int, int]) -> float:
    a, b = luminance(first), luminance(second)
    return (max(a, b) + 0.05) / (min(a, b) + 0.05)


def parse_hex(text: str) -> tuple[int, int, int]:
    text = text.lstrip("#")
    return tuple(int(text[i:i + 2], 16) for i in (0, 2, 4))  # type: ignore[return-value]


def blend(first: tuple[int, int, int], second: tuple[int, int, int], t: float) -> tuple[int, int, int]:
    return tuple(round(a + (b - a) * t) for a, b in zip(first, second))  # type: ignore[return-value]


# ---- INI handling (KDE .colors files: [Group] headers, key=value, # comments) ----
def read_scheme(path: Path) -> tuple[list[str], dict[str, dict[str, str]]]:
    lines: list[str] = []
    groups: dict[str, dict[str, str]] = {}
    current: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        stripped = line.strip()
        if stripped.startswith("[") and stripped.endswith("]"):
            current = groups.setdefault(stripped[1:-1], {})
        elif "=" in stripped and not stripped.startswith("#") and current is not None:
            key, value = stripped.split("=", 1)
            current[key] = value
        lines.append(line)
    return lines, groups


def render_scheme(lines: list[str], replaced: dict[str, dict[str, str]]) -> str:
    """Rewrites only the entries in `replaced` so the base file's layout survives,
    and fails if any requested entry has no line to replace."""
    out: list[str] = []
    current = ""
    written: set[tuple[str, str]] = set()
    for line in lines:
        stripped = line.strip()
        if stripped.startswith("[") and stripped.endswith("]"):
            current = stripped[1:-1]
        elif "=" in stripped and not stripped.startswith("#"):
            key = stripped.split("=", 1)[0]
            if key in replaced.get(current, {}):
                line = f"{key}={replaced[current][key]}"
                written.add((current, key))
        out.append(line)
    wanted = {(group, key) for group, entries in replaced.items() for key in entries}
    missing = sorted(wanted - written)
    if missing:
        raise SystemExit(f"base scheme lacks {', '.join(f'{g}/{k}' for g, k in missing)}; nothing written")
    return "\n".join(out) + "\n"


# ---- derivation ----
def rgb_of(text: str) -> tuple[int, int, int]:
    return tuple(int(v) for v in text.split(","))  # type: ignore[return-value]


# Moves a tone toward white or black (whichever raises contrast) until it clears the floor.
def lift(tone: tuple[int, int, int], surfaces: list[tuple[int, int, int]], floor: float, role: str) -> tuple[int, int, int]:
    # Mixed-polarity surfaces (one dark, one light) can never both clear a floor
    # from one tone; detect that up front instead of oscillating between them.
    polarity = {luminance(s) > 0.5 for s in surfaces}
    if len(polarity) != 1:
        raise SystemExit(f"{role}: surfaces {surfaces} mix light and dark; one tone cannot clear {floor}:1 on both")
    # Pick the direction by its reachable endpoint, not step by step: a tone that
    # already sits lighter than its surface gains a little contrast toward white
    # for a few steps and hits a ceiling, while the real headroom lies through the
    # surface toward black. Greedy steps never cross that valley.
    endpoints = {(255, 255, 255): min(contrast((255, 255, 255), s) for s in surfaces),
                 (0, 0, 0): min(contrast((0, 0, 0), s) for s in surfaces)}
    goal = max(endpoints, key=endpoints.get)
    if endpoints[goal] < floor:
        raise SystemExit(f"{role}: neither white nor black clears {floor}:1 on {surfaces}")
    current = tone
    for _ in range(64):
        if all(contrast(current, s) >= floor for s in surfaces):
            return current
        current = blend(current, goal, 0.08)
    raise SystemExit(f"{role}: cannot reach {floor}:1 from {tone}")


def derive(base_groups: dict[str, dict[str, str]], accent: tuple[int, int, int]) -> dict[str, dict[str, str]]:
    replaced: dict[str, dict[str, str]] = {}
    selection = base_groups["Colors:Selection"]
    foregrounds = [rgb_of(v) for k, v in selection.items() if k.startswith("Foreground")]
    # The fill must carry its own near-white (dark schemes) or near-dark (light
    # schemes) foregrounds, so its direction is fixed by the ink's polarity.
    direction = (0, 0, 0) if luminance(foregrounds[0]) > 0.5 else (255, 255, 255)
    window = rgb_of(base_groups["Colors:Window"]["BackgroundNormal"])
    fill = accent
    for _ in range(64):
        # Two floors pull in opposite directions: the ink wants the fill away from
        # itself, Window wants it away from the page. Satisfy whichever is failing.
        if not all(contrast(f, fill) >= FLOOR_TEXT for f in foregrounds):
            fill = blend(fill, direction, 0.08)
        elif contrast(fill, window) < FLOOR_SELECTION:
            fill = blend(fill, (255, 255, 255) if direction == (0, 0, 0) else (0, 0, 0), 0.08)
        else:
            break
    else:
        raise SystemExit(f"accent {accent} cannot carry the selection foregrounds at {FLOOR_TEXT}:1 "
                         f"and clear {FLOOR_SELECTION}:1 against Window")
    step = direction
    alternate = blend(fill, step, 0.12)
    replaced["Colors:Selection"] = {"BackgroundNormal": ",".join(map(str, fill)),
                                     "BackgroundAlternate": ",".join(map(str, alternate)),
                                     **{k: v for k, v in selection.items() if k.startswith("Decoration")}}
    # Rings per surface group; hover is muted first, as the Qt style does.
    for group in ("Colors:Window", "Colors:Button"):
        surface = rgb_of(base_groups[group]["BackgroundNormal"])
        alternate_surface = rgb_of(base_groups[group]["BackgroundAlternate"])
        focus = lift(accent, [surface, alternate_surface], FLOOR_FOCUS, f"{group}/DecorationFocus")
        hover = lift(blend(accent, surface, HOVER_MUTE), [surface, alternate_surface], FLOOR_HOVER, f"{group}/DecorationHover")
        replaced.setdefault(group, {}).update({"DecorationFocus": ",".join(map(str, focus)),
                                               "DecorationHover": ",".join(map(str, hover))})
    # Links wherever the base defines them.
    for group, entries in base_groups.items():
        if "ForegroundLink" in entries:
            surfaces = [rgb_of(entries["BackgroundNormal"]), rgb_of(entries["BackgroundAlternate"])]
            replaced.setdefault(group, {})["ForegroundLink"] = ",".join(map(str, lift(accent, surfaces, FLOOR_TEXT, f"{group}/ForegroundLink")))
    return replaced


def build(variant: str, accent_name: str) -> tuple[Path, str, str]:
    stem, display = BASES[variant]
    accent = parse_hex(PRESETS[(variant, accent_name)])
    base = SCHEMES / f"{stem}.colors"
    lines, groups = read_scheme(base)
    target = SCHEMES / f"{stem}-{ACCENTS[accent_name]}.colors"
    replaced = derive(groups, accent)
    replaced.setdefault("General", {})["Name"] = f"{display} {ACCENTS[accent_name]}"
    text = render_scheme(lines, replaced)
    fill = replaced["Colors:Selection"]["BackgroundNormal"]
    return target, text, (f"{display} {ACCENTS[accent_name]} <- accent {PRESETS[(variant, accent_name)]}, "
                          f"selection fill rgb({fill}), roles in {len(replaced)} groups")


def main(argv: list[str]) -> int:
    check = "--check" in argv
    failures = 0
    for (variant, accent_name) in PRESETS:
        target, text, summary = build(variant, accent_name)
        if check:
            # Read-only: the committed file is compared in memory and never rewritten,
            # so a drift leaves the evidence in place for git diff.
            before = target.read_text(encoding="utf-8") if target.exists() else ""
            if text != before:
                print(f"DRIFT {target.name} ({'missing' if target.exists() else 'absent'} on disk): regenerate with tools/accents/build-accents.py")
                failures += 1
            else:
                print(f"  unchanged {target.name}")
        else:
            target.write_text(text, encoding="utf-8")
            print(f"wrote {target.relative_to(ROOT)}: {summary}")
    if failures:
        return 1
    if not check:
        print(f"{len(PRESETS)} accent presets generated")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
