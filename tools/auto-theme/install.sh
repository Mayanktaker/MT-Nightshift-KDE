#!/usr/bin/env bash
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
#
# Installs two systemd user timers that select a light MT Dark variant in the
# morning and a dark one in the evening through `make select`, so the switch also
# restores the two values Plasma does not persist (frameContrast, KWin Padding*).
# Usage: install.sh <repo-dir> <day HH:MM> <night HH:MM> <day-variant> <night-variant>
set -euo pipefail

# Every value the timers depend on; nothing is guessed at run time.
repo=$1 day_time=$2 night_time=$3 day_variant=$4 night_variant=$5

# Refuse unknown variants and malformed times before touching systemd.
for variant in "$day_variant" "$night_variant"; do
  grep -q "^${variant}_STYLE " "$repo/Makefile" || { echo "unknown variant '$variant'" >&2; exit 1; }
done
for time in "$day_time" "$night_time"; do
  [[ "$time" =~ ^([01][0-9]|2[0-3]):[0-5][0-9]$ ]] || { echo "time must be HH:MM (00-23:00-59), got '$time'" >&2; exit 1; }
done
# The timers run `make select` in this checkout; a linked worktree will not outlive its branch.
if [ "$(git -C "$repo" rev-parse --git-dir 2>/dev/null)" != ".git" ]; then
  echo "warning: $repo is a linked worktree; reinstall from the canonical checkout after merging (the timers run make select here)" >&2
fi
make_bin=$(command -v make) || { echo "make not found in PATH" >&2; exit 1; }

# One oneshot service plus one timer per switch; the timers fire only while the
# user session runs, which is the only time the look matters.
units_dir="$HOME/.config/systemd/user"
mkdir -p "$units_dir"
write_unit() {
  local name=$1 time=$2 variant=$3
  printf '%s\n' '[Unit]' "Description=MT Dark KDE: select the $variant look" '' '[Service]' 'Type=oneshot' \
    "WorkingDirectory=$repo" "ExecStart=$make_bin --no-print-directory select VARIANT=$variant" \
    > "$units_dir/mt-auto-theme-$name.service"
  printf '%s\n' '[Unit]' "Description=MT Dark KDE: $name look at $time" '' '[Timer]' \
    "OnCalendar=*-*-* $time:00" 'Persistent=false' '' '[Install]' 'WantedBy=timers.target' \
    > "$units_dir/mt-auto-theme-$name.timer"
}
write_unit day "$day_time" "$day_variant"
write_unit night "$night_time" "$night_variant"

systemctl --user daemon-reload
systemctl --user enable --now mt-auto-theme-day.timer mt-auto-theme-night.timer
echo "$day_variant at $day_time, $night_variant at $night_time:"
systemctl --user list-timers 'mt-auto-theme-*' --no-pager
