#!/usr/bin/env python3
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONTSRC = os.path.join(HERE, "fontsrc")
OUT = os.path.join(HERE, "..", "src", "font_plex.h")

COLS, ROWS = 16, 8
SCALE = 2

CELLS = {
    "sm": dict(ch=18, t=1, mono_cw=8),
    "lg": dict(ch=30, t=2, mono_cw=13),
}

FACES = [
    ("plex", False, {
        "sm": dict(ttf="IBMPlexMono-Regular.ttf",  px=13, var=None,    base=14, cw=8),
        "lg": dict(ttf="IBMPlexMono-SemiBold.ttf", px=22, var=None,    base=23, cw=13),
    }),
    ("pixel", True, {
        "sm": dict(ttf="PixelifySans-VF.ttf", px=16, var=[400.0], base=14, cw=14),
        "lg": dict(ttf="PixelifySans-VF.ttf", px=28, var=[700.0], base=24, cw=25),
    }),
]

BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

BOX = {
    0x14: (1, 1, 0, 0),
    0x15: (0, 0, 1, 1),
    0x16: (0, 1, 0, 1),
    0x17: (1, 0, 0, 1),
    0x18: (0, 1, 1, 0),
    0x19: (1, 0, 1, 0),
    0x1A: (0, 1, 1, 1),
    0x1B: (1, 0, 1, 1),
    0x1C: (1, 1, 0, 1),
    0x1D: (1, 1, 1, 0),
    0x1E: (1, 1, 1, 1),
}


def shade(cov, cw, ch, p):
    for y in range(ch):
        for x in range(cw):
            if BAYER4[y % 4][x % 4] < p * 16.0:
                cov[y][x] = 255


def left_eighths(cov, cw, ch, k):
    fill = int(round(k * cw / 8.0))
    for y in range(ch):
        for x in range(fill):
            cov[y][x] = 255


def dot(cov, cw, ch):
    s = 2 if cw < 11 else 3
    x0 = (cw - s) // 2
    y0 = (ch - s) // 2
    for y in range(y0, y0 + s):
        for x in range(x0, x0 + s):
            cov[y][x] = 255


def box(cov, cw, ch, arms, t):
    left, right, up, down = arms
    cx, cy = cw // 2, ch // 2
    h = t // 2
    ys = range(cy - h, cy - h + t)
    xs = range(cx - h, cx - h + t)
    for y in ys:
        if 0 <= y < ch:
            if left:
                for x in range(0, cx + 1):
                    cov[y][x] = 255
            if right:
                for x in range(cx, cw):
                    cov[y][x] = 255
    for x in xs:
        if 0 <= x < cw:
            if up:
                for y in range(0, cy + 1):
                    cov[y][x] = 255
            if down:
                for y in range(cy, ch):
                    cov[y][x] = 255


def load_font(ttf, px, var):
    font = ImageFont.truetype(os.path.join(FONTSRC, ttf), px)
    if var is not None:
        try:
            font.set_variation_by_axes(var)
        except Exception as e:
            print("  !! set_variation failed:", e)
    return font


def render_size(ttf, px, var, cw, ch, base, t, prop, mono_cw):
    font = load_font(ttf, px * SCALE, var)
    CW, CH = cw * SCALE, ch * SCALE
    W, H = COLS * CW, ROWS * CH
    atlas = [[0] * W for _ in range(H)]
    advance = [mono_cw * SCALE] * 128

    def blit_cell(code, cov):
        ox, oy = (code % COLS) * CW, (code // COLS) * CH
        for y in range(CH):
            for x in range(CW):
                if cov[y][x]:
                    atlas[oy + y][ox + x] = cov[y][x]

    for code in range(32, 127):
        cell = Image.new("L", (CW, CH), 0)
        d = ImageDraw.Draw(cell)
        if prop:
            ox = 0
            advance[code] = max(1, min(CW, int(round(font.getlength(chr(code))))))
        else:
            bb = d.textbbox((0, 0), chr(code), font=font, anchor="ls")
            ox = max(0, int(round((CW - (bb[2] - bb[0])) / 2 - bb[0])))
            advance[code] = CW
        d.text((ox, base * SCALE), chr(code), font=font, fill=255, anchor="ls")
        p = cell.load()
        blit_cell(code, [[p[x, y] for x in range(CW)] for y in range(CH)])

    def proc(code, fn):
        cov = [[0] * cw for _ in range(ch)]
        fn(cov)
        blit_cell(code, [[cov[y // SCALE][x // SCALE] for x in range(CW)]
                         for y in range(CH)])

    for k in range(1, 8):
        proc(k, lambda c, k=k: left_eighths(c, mono_cw, ch, k))
    proc(0x0E, lambda c: shade(c, mono_cw, ch, 0.22))
    proc(0x0F, lambda c: shade(c, mono_cw, ch, 0.50))
    proc(0x10, lambda c: shade(c, mono_cw, ch, 1.01))
    proc(0x11, lambda c: shade(c, mono_cw, ch, 0.78))
    proc(0x12, lambda c: dot(c, mono_cw, ch))
    for code, arms in BOX.items():
        proc(code, lambda c, a=arms: box(c, mono_cw, ch, a, t))

    flat = [atlas[y][x] for y in range(H) for x in range(W)]
    return W, H, flat, advance


PREFIX = {"plex": "PLEX", "pixel": "PIX"}


def main():
    out = {}
    for face, prop, sizes in FACES:
        out[face] = {}
        for sz, spec in sizes.items():
            cell = CELLS[sz]
            W, H, flat, adv = render_size(spec["ttf"], spec["px"], spec["var"],
                                          spec["cw"], cell["ch"], spec["base"],
                                          cell["t"], prop, cell["mono_cw"])
            out[face][sz] = dict(W=W, H=H, cw=spec["cw"] * SCALE, ch=cell["ch"] * SCALE,
                                 flat=flat, adv=adv, prop=prop)
            print(f"[{face}.{sz}] {spec['ttf']} px={spec['px']} "
                  f"cell={spec['cw']}x{cell['ch']} atlas={W}x{H} prop={prop} "
                  f"bytes={len(flat)}")

    with open(OUT, "w", newline="\n") as f:
        f.write("#ifndef FONT_PLEX_H\n#define FONT_PLEX_H\n\n")
        f.write(f"#define PLEX_COLS {COLS}\n#define PLEX_ROWS {ROWS}\n\n")
        for face in ("plex", "pixel"):
            p = PREFIX[face]
            for sz in ("sm", "lg"):
                d = out[face][sz]
                u = sz.upper()
                f.write(f"#define {p}_{u}_CW {d['cw']}\n")
                f.write(f"#define {p}_{u}_CH {d['ch']}\n")
                f.write(f"#define {p}_{u}_W {d['W']}\n")
                f.write(f"#define {p}_{u}_H {d['H']}\n\n")
        for face in ("plex", "pixel"):
            p = PREFIX[face]
            for sz in ("sm", "lg"):
                d = out[face][sz]
                u = sz.upper()
                f.write(f"static const unsigned char {face}_{sz}"
                        f"[{p}_{u}_W*{p}_{u}_H] = {{\n")
                for i in range(0, len(d["flat"]), 24):
                    f.write("  " + ",".join(str(v) for v in d["flat"][i:i + 24]) + ",\n")
                f.write("};\n\n")
                if d["prop"]:
                    f.write(f"static const unsigned char {face}_{sz}_adv[128] = {{\n")
                    for i in range(0, 128, 16):
                        f.write("  " + ",".join(str(v) for v in d["adv"][i:i + 16]) + ",\n")
                    f.write("};\n\n")
        f.write("#endif\n")
    print("wrote", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
