#!/usr/bin/env python3
"""Maakt ui/achtergrond/*.png: verlopen in de kleurdiepte van het scherm (RGB565), met fijne ruis tegen strepen.

Vraagt pillow. Alleen opnieuw draaien als de kleuren veranderen: achtergrond.py
"""
import colorsys, math, pathlib
from PIL import Image

B, H = 240, 320
UIT = pathlib.Path(__file__).parent.parent / "ui/achtergrond"
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def meng(stops, p):
    for (a, ka), (b, kb) in zip(stops, stops[1:]):
        if p <= b:
            f = max(0, (p - a) / (b - a))
            return [x + (y - x) * f for x, y in zip(ka, kb)]
    return stops[-1][1]


def hex_(s): return [int(s[i:i + 2], 16) for i in (0, 2, 4)]


def lampen(x, y):  # linear-gradient(35deg, ...) uit voorbeeld/index.html
    h = math.radians(35)
    lang = abs(B * math.sin(h)) + abs(H * math.cos(h))
    p = ((x - B / 2) * math.sin(h) - (y - H / 2) * math.cos(h)) / lang + .5
    return meng([(0, hex_("9100a8")), (.38, hex_("e6009c")), (.56, hex_("ff147e")), (.78, hex_("fb6a50")), (1, hex_("cf8a25"))], p)


def kleurveld(x, y):  # zelfde regel als paneel::kleur()
    dx, dy = x - B / 2, y - H / 2
    return [c * 255 for c in colorsys.hsv_to_rgb(math.atan2(dx, -dy) / (2 * math.pi) % 1, min(1, math.hypot(dx, dy) / 124), 1)]


for naam, f in (("lampen", lampen), ("kleurveld", kleurveld)):
    im = Image.new("RGB", (B, H))
    for y in range(H):
        for x in range(B):
            r = (BAYER[y % 4][x % 4] + .5) / 16
            px = []
            for c, bits in zip(f(x + .5, y + .5), (5, 6, 5)):
                n = (1 << bits) - 1
                px.append(round(min(n, int(c / 255 * n + r)) * 255 / n))
            im.putpixel((x, y), tuple(px))
    UIT.mkdir(parents=True, exist_ok=True)
    im.save(UIT / f"{naam}.png", optimize=True)
