#!/usr/bin/env python3
"""Odtwarza polecenia rysowania z harness (stdout) do obrazkow PNG 320x240 (skala x3)."""
import sys, os
from PIL import Image, ImageDraw, ImageFont
S = 3
FONTS = {1: 8, 2: 12, 4: 20}
def col(v):
    r = (v >> 11) & 31; g = (v >> 5) & 63; b = v & 31
    return (r * 255 // 31, g * 255 // 63, b * 255 // 31)
def font(f):
    return ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", FONTS.get(f, 12) * S)
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
img = d = None; name = ""
for line in sys.stdin:
    line = line.rstrip("\n"); p = line.split(" ")
    c = p[0]
    if d is None and c != "scene": continue
    if c == "scene":
        name = p[1]; img = Image.new("RGB", (320 * S, 240 * S), (0, 0, 0)); d = ImageDraw.Draw(img)
    elif c == "end":
        img.save(f"{out}/{name}.png"); print("ok", name)
    elif c == "clear": d.rectangle([0, 0, 320 * S, 240 * S], fill=col(int(p[1])))
    elif c == "fillrect":
        x, y, w, h = map(int, p[1:5]); d.rectangle([x * S, y * S, (x + w) * S - 1, (y + h) * S - 1], fill=col(int(p[5])))
    elif c == "rect":
        x, y, w, h = map(int, p[1:5]); d.rectangle([x * S, y * S, (x + w) * S - 1, (y + h) * S - 1], outline=col(int(p[5])), width=S)
    elif c == "fillcircle":
        x, y, r = map(int, p[1:4]); d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=col(int(p[4])))
    elif c == "circle":
        x, y, r = map(int, p[1:4]); d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], outline=col(int(p[4])), width=S)
    elif c == "text":
        x, y, f, fg, bg = map(int, p[1:6]); s = " ".join(p[6:]); ft = font(f)
        l, t, r, b = d.textbbox((x * S, y * S), s, font=ft)
        d.rectangle([x * S, y * S, max(r, x * S), (y + FONTS.get(f, 12) + 2) * S], fill=col(bg))
        d.text((x * S, y * S), s, font=ft, fill=col(fg))
