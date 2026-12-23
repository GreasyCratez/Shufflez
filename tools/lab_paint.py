"""lab_paint.py - the print on a Lab set panel and on its key caps (3x screen pixels), for lab_plates.py to bake.

    python tools/lab_paint.py build/params.json      writes build/chassis/print.png, key_<n>.png, key_<n>_lit.png, layout.json

Dark ink on the pale stone of Strataz. Colour has one job: columns A, B and C each have a colour (title tab, read-outs, lit
key, their part of the pad's picture); column D, the same on every tool, stays neutral. Uses gc_mark.stamp for the
Greasy.wtf logo (never text). SAME FILE IN EVERY PLUGIN OF THE SET; the master is plugins/Shufflez/tools.
"""
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import lab_geom as G  # noqa: E402

S = 3
STONE = (226, 219, 203)
INK = (38, 34, 32)
SOFT = (92, 84, 76)
RULE = (150, 141, 127)
CREAM = (244, 238, 226)
CAP = (224, 216, 200)
ICON = (48, 42)                                  # the badge at the right end of the header, screen pixels
OUT = os.path.join(os.path.dirname(HERE), "build", "chassis")


def deep(c, f):
    return tuple(int(v * f) for v in c)


def tab_colour(c):
    """a column colour dark enough for cream lettering (at least 5:1)"""
    def lum(q):
        a = [v / 255 / 12.92 if v <= 10 else ((v / 255 + .055) / 1.055) ** 2.4 for v in q]
        return .2126 * a[0] + .7152 * a[1] + .0722 * a[2]
    f = 0.75
    while (lum(CREAM) + .05) / (lum(deep(c, f)) + .05) < 5.0:
        f -= 0.02
    return deep(c, f)


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def width(s, size, track=0.0, kind="semi"):
    f = font(size, kind)
    return sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)


def text(d, x, y, s, size, fill=INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    w = width(s, size, track, kind)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def frame(d, box, title, tab=INK):
    x0, y0, x1, y1 = box
    d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=9 * S, outline=SOFT, width=int(1.4 * S))
    w = width(title, 19, 1.8)
    d.rounded_rectangle([x0 * S, y0 * S, (x0 + w + 30) * S, (y0 + G.TAB_H) * S], radius=9 * S, fill=tab)
    d.rectangle([x0 * S, (y0 + 12) * S, (x0 + 12) * S, (y0 + G.TAB_H) * S], fill=tab)
    d.rectangle([(x0 + w + 18) * S, y0 * S, (x0 + w + 30) * S, (y0 + 12) * S], fill=tab)
    text(d, x0 + 15, y0 + G.TAB_H / 2.0 - 0.5, title, 19, CREAM, "lm", 1.8)


def scale(d, x, y, bipolar, steps=0):
    r = G.KNOB[0] * G.PPU
    few = 2 <= steps <= 12
    n = steps if few else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * i / (n - 1))
        major = few or i in (0, n - 1) or i == n // 2
        centre = bipolar and i == n // 2
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r + 4.5, r + (12 if centre else 11 if major else 8.5))]
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=INK if major else SOFT,
               width=int((3.2 if centre else 2.2 if major else 1.5) * S))


def stone():
    """limestone: a fine grain and a few bedding planes that wander across the panel (Strataz's)"""
    rng = np.random.default_rng(8)
    h, w = G.H * S, G.W * S
    y = np.arange(h)[:, None] / h
    x = np.arange(w)[None, :] / w
    wave = 0.018 * np.sin(5.1 * x + 1) + 0.008 * np.sin(13.7 * x + 2) + 0.05 * x
    v = np.zeros((h, w), np.float32)
    for c, wd, a in ((.08, .03, -3), (.21, .012, 4), (.34, .05, -4), (.47, .01, -5), (.58, .04, 4), (.71, .014, -4), (.83, .05, 3), (.95, .02, -5)):
        v += a * np.exp(-((y - c + wave) / wd) ** 2)
    speck = Image.fromarray((rng.random((h // 2, w // 2)) * 255).astype(np.uint8)).resize((w, h), Image.BILINEAR).filter(ImageFilter.GaussianBlur(1.2))
    v += (np.asarray(speck, np.float32) - 127) * .055
    im = np.array(STONE, np.float32)[None, None] + v[..., None] * np.array([1, .97, .88], np.float32)
    return Image.fromarray(np.clip(im, 0, 255).astype(np.uint8))


def icon_tile(spec):
    """SPEC["icon"] draws on a 480 x 420 canvas (keep to x 60..420, y 50..370), in the tool's three colours"""
    w, h = 480, 420
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([0, 0, w - 1, h - 1], 80, fill=(60, 54, 49, 255))
    d.rounded_rectangle([12, 12, w - 13, h - 13], 70, fill=(20, 18, 18, 255))
    spec["icon"](d, [tuple(c) for c in spec["colours"]])
    return im.resize((int(ICON[0] * S), int(ICON[1] * S)), Image.LANCZOS)


def header(im, d, spec):
    y = G.HEADER_Y
    gc_mark.stamp(im, 64 * S, int((y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, INK)
    x = 182 + text(d, 182, y - 1, spec["name"].upper(), 31, INK, "lm", 5.5, "black") + 20
    d.line([x * S, (y - 14) * S, x * S, (y + 14) * S], fill=SOFT, width=int(1.4 * S))
    text(d, x + 20, y, spec["tagline"], 22, SOFT, "lm", 0.4, "medium")
    x1 = G.W - 74 - text(d, G.W - 74, y, spec["type"].upper(), 22, INK, "rm", 3.2) - 16
    badge = icon_tile(spec)                                    # the tool's own picture, on a dark enamel tile
    im.paste(badge, (int((x1 - ICON[0]) * S), int((y - ICON[1] / 2.0) * S)), badge)
    d.line([44 * S, 57 * S, (G.W - 44) * S, 57 * S], fill=RULE, width=int(1.2 * S))


def cell_name(d, cell, s):
    """the printed name over the glass; a long one gets smaller, then starts a little further left"""
    x, y = G.parts(cell)["name"]
    right = G.parts(cell)["window"][2]
    size, track = 21, 1.0
    while width(s, size, track) > right - x + 8 and (size > 19 or track > 0):
        if track > 0:
            track = round(track - 0.25, 2)
        else:
            size -= 0.5
    text(d, min(x, right - width(s, size, track)), y, s, size, INK, "lm", track)


def key_print(path, box, s, base, lit, colour):
    w, h = box[2] - box[0], box[3] - box[1]
    im = Image.new("RGB", (w * S, h * S), base)
    d = ImageDraw.Draw(im)
    ink = (16, 13, 11)
    wide = width(s, 23, 1.6, "black")
    x = (w - wide - 26) / 2.0
    r = 6.5                                                   # a lamp beside the word, so the state is not only a colour
    d.ellipse([(x - r + 6) * S, (h / 2.0 - r) * S, (x + r + 6) * S, (h / 2.0 + r) * S],
              fill=(255, 252, 240) if lit else (92, 84, 76), outline=ink, width=int(1.6 * S))
    text(d, x + 26, h / 2.0 - 1, s, 23, ink, "lm", 1.6, "black")
    im.save(path)


def paint(spec, params):
    os.makedirs(OUT, exist_ok=True)
    lay = G.layout(spec, params)
    im = stone()
    d = ImageDraw.Draw(im)
    header(im, d, spec)
    frame(d, G.PAD_FRAME, spec["pad_title"].upper())
    for c, title in enumerate(list(spec["tabs"]) + ["OUT"]):
        frame(d, G.column_box(c), title.upper(), tab_colour(spec["colours"][c]) if c < 3 else INK)
    bipolar = set(spec.get("bipolar", ())) | {"Level"}
    for q in lay["cells"]:
        cell = G.cell_rect(q["c"], q["r"])
        s = spec.get("labels", {}).get(q["par"], q["par"]).upper()
        if q["switch"]:
            tag = "%d%d" % (q["c"], q["r"])
            col = tuple(spec["colours"][q["c"]])
            key_print(os.path.join(OUT, "key_%s.png" % tag), G.key_rect(cell), s, CAP, False, col)
            key_print(os.path.join(OUT, "key_%s_lit.png" % tag), G.key_rect(cell), s, col, True, col)
            continue
        scale(d, *G.parts(cell)["knob"], q["par"] in bipolar, q["steps"])
        cell_name(d, cell, s)
    im.save(os.path.join(OUT, "print.png"))
    with open(os.path.join(OUT, "layout.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(lay, f, indent=1)
    print("lab_paint: %s printed" % spec["name"])


if __name__ == "__main__":
    import make_skin
    with open(sys.argv[1], encoding="utf-8") as fh:
        paint(make_skin.SPEC, json.load(fh)["params"])
