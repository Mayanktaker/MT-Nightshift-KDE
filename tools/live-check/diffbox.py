# © Mayanktaker Computers & Web Development | https://mayanktaker.com
# SPDX-FileCopyrightText: 2026 Mayanktaker Computers & Web Development
# SPDX-License-Identifier: LGPL-2.0-or-later
#!/usr/bin/env python3
"""Bounding box of pixels that differ between two captures, optionally filtered by size."""
import sys
from PIL import Image
import numpy as np

a = np.asarray(Image.open(sys.argv[1]).convert("RGB")).astype(int)
b = np.asarray(Image.open(sys.argv[2]).convert("RGB")).astype(int)
if a.shape != b.shape:
    print(f"size mismatch {a.shape} vs {b.shape}"); sys.exit(2)
changed = np.abs(a - b).sum(axis=2) > 24
ys, xs = np.where(changed)
if len(ys) == 0:
    print("no change"); sys.exit(0)
n = len(ys)
print(f"changed {n} px  bbox x={xs.min()}..{xs.max()} y={ys.min()}..{ys.max()} ({xs.max() - xs.min() + 1}x{ys.max() - ys.min() + 1})")
if n < 2000:
    for y, x in list(zip(ys, xs))[:6]:
        print(f"  sample ({x},{y}) {tuple(a[y, x])} -> {tuple(b[y, x])}")
