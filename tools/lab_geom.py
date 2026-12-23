"""lab_geom.py - where everything sits on a Lab set page, in final screen pixels (1280 x 628).

The print painter (lab_paint.py), the Blender bake (lab_plates.py) and the skin (lab_skin.py) all read this one file, so
the art, the hardware and the touch areas cannot drift apart. Standard library only (Blender's Python imports it).
SAME FILE IN EVERY PLUGIN OF THE SET; the master is plugins/Shufflez/tools. The look is Strataz's: pale matte panel, black
knobs with a metal collar, dark glass read-outs, walnut cheeks, a frame with a title tab round every Q-Link column.

Camera is orthographic, tilted TILT degrees: rectangles stay rectangles, raised parts shift up a little.
"""
import math

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))
PANEL_Z = 0.42
CHEEK = 36
KNOB = (0.31, 0.36)
CAP = 0.56
SWEEP = 270.0

HEADER_Y = 32
COL_TOP, COL_BOT = 64, 620
TAB_H = 26
ROW0, PITCH, CELL_H = 98, 129, 124
COL_X0, COL_W, GAP = 408, 201, 8

PAD_FRAME = (44, COL_TOP, 400, COL_BOT)
PAD = (56, 100, 388, 608)                       # the XY pad's glass, also its touch area

COMMON = ["Wander", "Glide", "Mix", "Level"]    # column D, on every tool


def columns(spec):
    return [list(c) for c in spec["columns"]] + [COMMON]


def column_box(c):
    x = COL_X0 + (COL_W + GAP) * c
    return (x, COL_TOP, x + COL_W, COL_BOT)


def cell_rect(c, r):
    x = COL_X0 + (COL_W + GAP) * c
    return (x + 5, ROW0 + PITCH * r, x + COL_W - 5, ROW0 + PITCH * r + CELL_H)


def qlink_rect(c):
    x0, _, x1, _ = column_box(c)
    return (x0 + 3, ROW0 - 3, x1 - 3, ROW0 + PITCH * 3 + CELL_H + 3)


def parts(cell):
    x0, y0, x1, _ = cell
    return dict(knob=(x0 + 44, y0 + 68), name=(x0 + 86, y0 + 36), window=(x0 + 87, y0 + 56, x1 - 7, y0 + 98))


def key_rect(cell):
    """a switch is one wide key cap in its cell"""
    x0, y0, x1, _ = cell
    return (x0 + 12, y0 + 36, x1 - 12, y0 + 98)


def layout(spec, params):
    """everything the bake needs, as plain data"""
    by = {p["name"]: p for p in params}
    cells = []
    for c, col in enumerate(columns(spec)):
        for r, name in enumerate(col):
            p = by[name]
            cells.append(dict(par=name, c=c, r=r, switch=p["kind"] == "bool",
                              steps=len(p["choices"] or []) if p["kind"] == "choice" else 0))
    return dict(name=spec["name"], cells=cells, colours=[list(c) for c in spec["colours"]],
                print=[spec["tagline"], spec["type"], spec["icon"].__doc__, spec["pad_title"], list(spec["tabs"]), spec.get("labels", {}),
                       sorted(spec.get("bipolar", ()))])
