#!/usr/bin/env bash
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
#
# Queries KWin for the true cursor position through a throwaway script;
# prints "<x> <y>". Relative pointer injection drifts, so every live check
# aims with aim.sh, which reads this instead of trusting the offset.
set -euo pipefail
js="${LIVE_CHECK_DIR:-$(dirname "$0")}/cursor-pos.js"
id=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$js" cursorposprobe 2>/dev/null)
qdbus6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1 || true
sleep 0.4
pos=""
for attempt in 1 2 3; do
  pos=$(journalctl --user -u plasma-kwin_wayland.service --no-pager --since '-15 seconds' 2>/dev/null | grep -oE 'CURSOR_POS [0-9.]+ [0-9.]+' | tail -1 || true)
  [ -n "$pos" ] && break
  sleep 0.5
done
qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript cursorposprobe >/dev/null 2>&1 || true
[ -n "$pos" ] || { echo "QUERY_FAILED"; exit 1; }
echo "$(echo "$pos" | awk '{print int($2)}') $(echo "$pos" | awk '{print int($3)}')"
