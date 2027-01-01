#!/usr/bin/env bash
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
#
# Sweeps the task-manager icons on the panel, waiting for a tooltip at each stop;
# saves the capture with the tooltip and prints its bounding box. Panel band and
# icon range are arguments so other hosts can reuse it.
# Usage: tooltip-sweep.sh [x-from] [x-to] [panel-y] [step]
set -euo pipefail
D="${LIVE_CHECK_DIR:-$(cd "$(dirname "$0")" && pwd)}"
x_from=${1:-840} x_to=${2:-1190} py=${3:-1060} step=${4:-35}
C="${XDG_STATE_HOME:-$HOME/.local/state}/mt-dark-kde/captures"
mkdir -p "$C"
$D/aim.sh "$x_from" "$py" 8 >/dev/null
sleep 2; spectacle -b -n -o "$C/sweep-base.png" >/dev/null 2>&1; sleep 2
x=$x_from
while [ "$x" -le "$x_to" ]; do
  $D/aim.sh "$x" "$py" 8 >/dev/null; sleep 2.2
  out="$C/sweep-$x.png"; spectacle -b -n -o "$out" >/dev/null 2>&1; sleep 2
  hit=$(python3 "$D/diffbox.py" "$C/sweep-base.png" "$out" 2>/dev/null | head -1)
  case "$hit" in
    *changed*) echo "x=$x: $hit";;
  esac
  case "$hit" in
    *"changed "*[^0-9]*[0-9]*" px"*) : ;;
  esac
  # A tooltip is a compact blob; the sweep prints every stop and leaves the files.
  x=$((x + step))
done
echo "sweep done; captures in $C (compare with diffbox.py against sweep-base.png)"