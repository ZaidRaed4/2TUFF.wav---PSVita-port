#!/usr/bin/env python3
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "fontsrc", "IBMPlexMono-SemiBold.ttf")
SYS = os.path.join(HERE, "..", "vita", "sce_sys")
LIVE = os.path.join(SYS, "livearea", "contents")

PAPER = (228, 225, 214)
GRID = (210, 207, 196)
INK = (26, 26, 23)
ACCENT = (192, 72, 42)


def name_image(width):
    size = 200
    font = ImageFont.truetype(FONT, size)
    text = "2TUFF.WAV"
    track = 8
    total = int(sum(font.getlength(c) for c in text) + track * len(text)) + size
    im = Image.new("L", (total, size * 2), 0)
    d = ImageDraw.Draw(im)
    x = 0.0
    for c in text:
        d.text((x, 0), c, font=font, fill=255)
        x += font.getlength(c) + track
    im = im.crop(im.getbbox())
    return im.resize((width, max(1, round(im.height * width / im.width))), Image.LANCZOS)


def build(path, w, h, cell, name_w, line, gap, margin=None):
    im = Image.new("RGB", (w, h), PAPER)
    d = ImageDraw.Draw(im)
    lw = max(1, cell // 18)
    for x in range(cell, w, cell):
        d.rectangle([x, 0, x + lw - 1, h], fill=GRID)
    for y in range(cell, h, cell):
        d.rectangle([0, y, w, y + lw - 1], fill=GRID)
    mask = name_image(name_w)
    if margin is None:
        x = (w - mask.width) // 2
        y = (h - mask.height + gap + line) // 2
    else:
        x = w - margin - mask.width
        y = h - margin - mask.height
    im.paste(Image.new("RGB", mask.size, INK), (x, y), mask)
    d.rectangle([x, y - gap - line, x + mask.width - 1, y - gap - 1], fill=ACCENT)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.quantize(colors=256, dither=Image.Dither.NONE).save(path, optimize=True)
    print(os.path.relpath(path, HERE), im.size)


if __name__ == "__main__":
    build(os.path.join(SYS, "icon0.png"), 128, 128, 16, 106, 3, 6)
    build(os.path.join(SYS, "pic0.png"), 960, 544, 36, 296, 5, 12, 48)
    build(os.path.join(LIVE, "bg0.png"), 840, 500, 36, 296, 5, 12, 48)
    build(os.path.join(LIVE, "startup.png"), 280, 158, 18, 200, 4, 9)
