#!/usr/bin/env python3
"""Shufflez skin: only the page's SPEC; the Lab set's shared kit (tools/lab_*.py) paints, bakes and writes everything.

    XY pad:                  |  Fragment     Pitch In     Stereo       Wander
    Delay across,            |  Delay        Pitch Out    Reverse      Glide
    Fragment up and down     |  Density      Rand Pitch   Rand Size    Mix
                             |  Feedback     Envelope     Freeze       Level

Usage:  make_skin.py <build/params.json> <out skins dir> [--preview <dir>]
"""
import random

from PIL import ImageDraw

import lab_skin


def pad_art(im, colours):
    """Splices: rows of tape fragments of every length, a few lifted out of line."""
    d = ImageDraw.Draw(im, "RGBA")
    rng = random.Random(7)
    w, h = im.size
    rows = 11
    for r in range(rows):
        y = 80 + r * (h - 220) / (rows - 1)
        x = 90 + rng.uniform(0, 24)
        scale = 0.42 + 1.5 * (1 - r / (rows - 1))          # long fragments at the top, short at the bottom
        while x < w - 60:
            length = rng.uniform(26, 110) * scale
            if x + length > w - 30:
                break
            lift = rng.choice([0, 0, 0, 0, -13, 13])
            col = colours[rng.choice([0, 0, 0, 1, 2])]
            if rng.random() < 0.88:
                d.rounded_rectangle([x, y - 17 + lift, x + length, y + 17 + lift], 7, fill=col + (rng.choice([110, 145, 180]),))
            x += length + rng.uniform(8, 16)


def icon(d, colours):
    """two tracks crossing over, the sign for shuffle"""
    a, b, c = colours
    for col, y0, y1 in ((b, 290, 130), (a, 130, 290)):
        d.line([(62, y0), (150, y0), (270, y1), (330, y1)], fill=(20, 18, 18), width=74, joint="curve")
        d.line([(62, y0), (150, y0), (270, y1), (335, y1)], fill=col, width=42, joint="curve")
        d.polygon([(325, y1 - 62), (422, y1), (325, y1 + 62)], fill=col)
    d.rounded_rectangle([62, 192, 118, 228], 12, fill=c)


SPEC = {
    "name": "Shufflez",
    "type": "Grain",
    "colours": [(232, 116, 66), (104, 152, 226), (62, 190, 142)],
    "tagline": "micro-montage shuffler",
    "columns": [["Fragment", "Delay", "Density", "Feedback"],
                ["Pitch In", "Pitch Out", "Rand Pitch", "Envelope"],
                ["Stereo", "Reverse", "Rand Size", "Freeze"]],
    "bipolar": {"Pitch In", "Pitch Out"},
    "tabs": ["Splice", "Pitch", "Chance"],
    "pad_title": "Delay / Fragment",
    "pad": {"x": "Delay", "y": "Fragment", "x_label": "Delay", "y_label": "Fragment"},
    "pad_art": pad_art,
    "icon": icon,
}

if __name__ == "__main__":
    lab_skin.run(SPEC)
