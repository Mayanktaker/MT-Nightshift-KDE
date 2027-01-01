#!/usr/bin/env bash
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
#
# Launches a private Dolphin window, clicks its path bar's empty area through
# aim.sh, and captures before/after so the editable ring can be measured or
# eyeballed. Prints the two capture paths and the changed-pixel summary.
# Usage: ring-check.sh [click-x] [click-y]  (the path bar's empty area)
set -euo pipefail
D="${LIVE_CHECK_DIR:-$(cd "$(dirname "$0")" && pwd)}"
cx=${1:-3180} cy=${2:-284}
C="${XDG_STATE_HOME:-$HOME/.local/state}/mt-dark-kde/captures"
mkdir -p "$C"
tmp=/tmp/mt-ring-check; rm -rf "$tmp"; mkdir -p "$tmp"
(setsid nohup dolphin --new-window "$tmp" >/dev/null 2>&1 &); sleep 7
spectacle -b -n -o "$C/ring-before.png" >/dev/null 2>&1; sleep 2
$D/aim.sh "$cx" "$cy" 8 >/dev/null
ydotool click 0xC0; sleep 1.4
spectacle -b -n -o "$C/ring-after.png" >/dev/null 2>&1; sleep 2
echo "before: $C/ring-before.png"
echo "after:  $C/ring-after.png"
python3 "$D/diffbox.py" "$C/ring-before.png" "$C/ring-after.png" | head -1
echo "the window stays open for inspection; close it by hand"