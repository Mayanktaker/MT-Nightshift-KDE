#!/usr/bin/env bash
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
#
# Disables the day/night timers and moves their unit files out of systemd's way
# (nothing is deleted; they land under ~/.local/state with the date).
set -euo pipefail

units_dir="$HOME/.config/systemd/user"
keep="$HOME/.local/state/mt-dark-kde/removed-auto-theme-$(date +%F)"
for name in day night; do
  systemctl --user disable --now "mt-auto-theme-$name.timer" 2>/dev/null || true
done
mkdir -p "$keep"
for name in day night; do
  for kind in service timer; do
    [ -f "$units_dir/mt-auto-theme-$name.$kind" ] && mv "$units_dir/mt-auto-theme-$name.$kind" "$keep/"
  done
done
systemctl --user daemon-reload
echo "timers disabled; units kept in $keep"
