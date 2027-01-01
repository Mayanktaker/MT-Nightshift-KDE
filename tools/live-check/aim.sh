#!/usr/bin/env bash
# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
#
# Converges the cursor onto a target using KWin's true cursor position.
# Usage: aim.sh <tx> <ty> [tol]  - prints the final position. K_ACCEL seeds the
# relative-move acceleration estimate (ydotoold streams moves; K_ACCEL 1.78 on
# the Kubuntu working host). Relative events have no absolute mode here.
set -euo pipefail
D="${LIVE_CHECK_DIR:-$(cd "$(dirname "$0")" && pwd)}"
tx=$1 ty=$2 tol=${3:-2} k=${K_ACCEL:-1.78}
pos=$($D/cursor-pos.sh); px=${pos%% *}; py=${pos##* }
for i in 1 2 3 4 5 6 7 8; do
  dx=$((tx - px)); dy=$((ty - py))
  if [ ${dx#-} -le "$tol" ] && [ ${dy#-} -le "$tol" ]; then echo "$px $py"; exit 0; fi
  sx=$(awk -v d="$dx" -v k="$k" 'BEGIN{print d<0 ? int((d+1)/k) : (d>0 ? int((d-1)/k)+1 : 0)}')
  sy=$(awk -v d="$dy" -v k="$k" 'BEGIN{print d<0 ? int((d+1)/k) : (d>0 ? int((d-1)/k)+1 : 0)}')
  [ "$sx" -eq 0 ] && [ "$dx" -ne 0 ] && sx=$((dx > 0 ? 1 : -1)) || true
  [ "$sy" -eq 0 ] && [ "$dy" -ne 0 ] && sy=$((dy > 0 ? 1 : -1)) || true
  ydotool mousemove -x "$sx" -y "$sy"; sleep 1.2
  npos=$($D/cursor-pos.sh); npx=${npos%% *}; npy=${npos##* }
  ax=$((npx - px)); ay=$((npy - py))
  if [ "$sx" -ne 0 ]; then k=$(awk -v a="$ax" -v s="$sx" 'BEGIN{r=a/s; if(r<0) r=-r; if(r<1.0) r=1.0; if(r>3.0) r=3.0; printf "%.2f", r}'); fi
  px=$npx; py=$npy
done
echo "$px $py"; exit 0
