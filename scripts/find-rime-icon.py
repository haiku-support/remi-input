#!/usr/bin/env python3
"""Locate the blue Rime method icon in a VNC screenshot.

The Deskbar shelf is a strip at the top right. The Rime icon is a saturated
blue 16x16 tile containing a white mark; the leaf logo is larger and higher.
"""
import sys
from PIL import Image

path = sys.argv[1]
im = Image.open(path).convert("RGB")
w, h = im.size
points = []
for y in range(20, min(90, h)):
    for x in range(max(0, w - 300), w):
        r, g, b = im.getpixel((x, y))
        if b > 170 and b > r * 2 and b > g * 1.7:
            points.append((x, y))
if not points:
    sys.exit(1)
# Connected components on a coarse 4px grid.
cells = {}
for x, y in points:
    cells.setdefault((x // 4, y // 4), []).append((x, y))
seen = set()
components = []
for cell in cells:
    if cell in seen:
        continue
    stack = [cell]
    seen.add(cell)
    group = []
    while stack:
        cx, cy = stack.pop()
        group.extend(cells[(cx, cy)])
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                n = (cx + dx, cy + dy)
                if n in cells and n not in seen:
                    seen.add(n)
                    stack.append(n)
    components.append(group)
best = None
for group in components:
    xs = [p[0] for p in group]
    ys = [p[1] for p in group]
    width = max(xs) - min(xs) + 1
    height = max(ys) - min(ys) + 1
    if 10 <= width <= 24 and 10 <= height <= 24:
        if best is None or len(group) > len(best[0]):
            best = (group, xs, ys)
if best is None:
    sys.exit(2)
group, xs, ys = best
print((min(xs) + max(xs)) // 2, (min(ys) + max(ys)) // 2)
