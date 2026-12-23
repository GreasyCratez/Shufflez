#!/usr/bin/env python3
"""lab_skin.py - the one-page skin shared by the GreasyCratez "Lab" set (Bandz, Combz, Swarmz, Orbitz, Frostz,
Spiralz, Resonz, Shufflez).

THE SAME FILE IN EVERY PLUGIN OF THE SET, like lab_geom.py, lab_paint.py and lab_plates.py. The master copies are in
plugins/Shufflez/tools: change them there, copy, compare the hashes, rebuild them all. A plugin's own tools/make_skin.py is
only a SPEC handed to run().

One page, sixteen controls, four Q-Link columns read top to bottom, and an XY pad for the tool's two main controls:

    |                   |  A1   B1   C1   Wander
    |  the XY pad       |  A2   B2   C2   Glide
    |  (two of the      |  A3   B3   C3   Mix
    |  sixteen controls)|  A4   B4   C4   Level

Column D is the same on every tool of the set. Look (0.2.0, the owner's request 2026-12-22): Strataz's pale panel, black
knobs, dark glass and walnut, rendered in Blender (tools/chassis/plate.png); this file adds everything that moves.

SPEC keys:
    name, tagline, type   header: plugin name, one short line, the kind of effect
    icon      function(draw, colours): the tool's own badge at the right of the header (canvas: lab_paint.icon_tile)
    columns   three lists of four parameter names: A, B, C      tabs      their three titles
    colours   three (r, g, b): the colour code of columns A, B and C
    labels    {parameter name: label on the panel} (optional; default = the name)
    bipolar   set of parameter names whose knob is centred (optional)
    pad       {"x": parameter, "y": parameter, "x_label": text, "y_label": text}     pad_title  title of its frame
    pad_art   function(image, colours): draws the pad's picture on a transparent RGBA image at twice the pad's size;
              the puck is white and must stay the brightest thing

Usage (from make_skin.py):  lab_skin.run(SPEC)   with the arguments  <build/params.json> <out skins dir> [--preview <dir>]
After a change to names, columns, colours or the kit:  python tools/lab_paint.py build/params.json, then
blender -b -P tools/lab_plates.py   (needed only then; the baked plate is part of the project)
"""
import argparse
import colorsys
import json
import os
import shutil
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK_TOOLS = os.path.join(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."), "tools")
sys.path.insert(0, SDK_TOOLS)
from gen_ui import (Obj, obj, dump_json, entry, component_definition, action, knob_filmstrip_data,  # noqa: E402
                    button_data, knob_overlay_data, overlay_component)
sys.path.insert(0, HERE)
import lab_geom as G            # noqa: E402  (the Greasy.wtf mark is printed by lab_paint.py with gc_mark)
from knob_indent_line import indent_line_strip  # noqa: E402

CHASSIS = os.path.join(HERE, "chassis")
FONT_NAME = "Titillium Web"
WARM = (250, 240, 220)
FOCUS = (196, 120, 40)
GLASS = (13, 12, 12)
KNOB_BOX, KNOB_F = 70, 101
VALUE_SIZE = 25
PUCK = 64


def argb(c, a=255):
    return "%02x%02x%02x%02x" % (a, c[0], c[1], c[2])


def B(x, y, w, h):
    return "%d %d %d %d" % (round(x), round(y), round(w), round(h))


def box(q):
    return B(q[0], q[1], q[2] - q[0], q[3] - q[1])


def qrects():
    return [box(G.qlink_rect(c)) for c in range(4)]


def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def grad(colours, t):
    """the column colours as one ramp, t = 0..1"""
    p = max(0.0, min(0.9999, t)) * (len(colours) - 1)
    a, b = (colorsys.rgb_to_hsv(*(v / 255.0 for v in colours[int(p) + k])) for k in (0, 1))
    t = p - int(p)
    dh = (b[0] - a[0] + 0.5) % 1.0 - 0.5                      # the short way round the hues, so the middle is never grey
    return tuple(int(round(v * 255)) for v in colorsys.hsv_to_rgb((a[0] + dh * t) % 1.0, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t))


def readout(spec, c):
    return WARM if c == 3 else mix(spec["colours"][c], WARM, 0.45)


# ----------------------------------------------------------------------------------------------------------- art
def font(name, size):
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(size))


def tracked(d, x, y, s, f, fill, track, right=False):
    w = sum(f.getlength(c) for c in s) + track * (len(s) - 1)
    x -= w if right else 0
    for c in s:
        d.text((x, y), c, font=f, fill=fill, anchor="lm")
        x += f.getlength(c) + track


def pointer_strip():
    with open(os.path.join(CHASSIS, "pointer.json"), encoding="utf-8") as f:
        ptr = json.load(f)
    c = KNOB_BOX / 2.0
    return indent_line_strip(KNOB_BOX, KNOB_F, (c, c + ptr["dy"]), (ptr["rx"], 0), (0, -ptr["ry"]),
                             sweep=G.SWEEP, rho=(0.16, 0.95), width=0.19, depth=1.0, paint=(250, 246, 238))


def puck_img():
    s, k = PUCK, 4
    im = Image.new("RGBA", (s * k, s * k), (255, 250, 236, 0))
    c = s * k / 2
    for i in range(24):                                       # a soft glow
        r = (31 - i * 0.6) * k
        lay = Image.new("RGBA", im.size, (255, 250, 236, 0))
        ImageDraw.Draw(lay).ellipse([c - r, c - r, c + r, c + r], fill=(255, 250, 236, 9))
        im = Image.alpha_composite(im, lay)
    d = ImageDraw.Draw(im)
    for r, col in ((18, (255, 252, 244, 255)), (14, (16, 14, 13, 255)), (6.5, (255, 252, 244, 255))):
        d.ellipse([c - r * k, c - r * k, c + r * k, c + r * k], fill=col)
    return im.resize((s, s), Image.LANCZOS)


def pad_bed(spec):
    """what is behind the pad's glass: a quiet grid, the tool's picture, the two axis captions"""
    w, h = G.PAD[2] - G.PAD[0], G.PAD[3] - G.PAD[1]
    im = Image.new("RGBA", (w * 2, h * 2), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for k in range(1, 6):
        d.line([k * w * 2 // 6, 6, k * w * 2 // 6, h * 2 - 6], fill=WARM + (30 if k == 3 else 15,), width=2)
    for k in range(1, 8):
        d.line([6, k * h * 2 // 8, w * 2 - 6, k * h * 2 // 8], fill=WARM + (30 if k == 4 else 15,), width=2)
    art = Image.new("RGBA", im.size, (0, 0, 0, 0))
    spec["pad_art"](art, [tuple(c) for c in spec["colours"]])
    im = Image.alpha_composite(im, art)
    f = font("BarlowSemiCondensed-SemiBold.ttf", 44)
    axis = lambda n: next((mix(spec["colours"][c], WARM, .45) for c in range(3) if n in spec["columns"][c]), WARM) + (255,)
    tracked(ImageDraw.Draw(im), w * 2 - 24, h * 2 - 36, spec["pad"]["x_label"].upper() + "  >", f, axis(spec["pad"]["x"]), 3, True)
    lab = Image.new("RGBA", (h * 2, 72), (0, 0, 0, 0))
    tracked(ImageDraw.Draw(lab), h * 2 - 24, 36, spec["pad"]["y_label"].upper() + "  >", f, axis(spec["pad"]["y"]), 3, True)
    im.alpha_composite(lab.rotate(90, expand=True), (4, 0))
    return im.resize((w, h), Image.LANCZOS)


# ----------------------------------------------------------------------------------------------------------- TUI
def label(colour, height, just, style="SemiBold"):
    return Obj([("version", 1),
                ("textStyle", obj(("version", 1),
                                  ("font", obj(("version", 1), ("name", FONT_NAME), ("style", style), ("height", float(height)))),
                                  ("colour", argb(colour)), ("justification", just + " verticallyCentred"), ("case", "Original"))),
                ("type", "Value"), ("handleName", "Data")])


def build_tui(spec, P, switches, bipolar, choices):
    HD = lambda n: "Parameter %d" % P[n]
    DATA = obj(("version", 1), ("handleName", "Data"))
    x0, y0, x1, y1 = G.cell_rect(0, 0)
    w, h = x1 - x0, y1 - y0
    p = G.parts((0, 0, w, h))
    kx, ky = p["knob"]
    gx0, gy0, gx1, gy1 = p["window"]
    defs, ch = [], [entry("pad", "XYPad", obj(("version", 1), ("xPositionHandle", HD(spec["pad"]["x"])), ("yPositionHandle", HD(spec["pad"]["y"])),
                                              ("image", "puck.png")), box(G.PAD), "No", "Show", "Always")]
    for c in range(4):
        for kind, ov in (("", "knob overlay"), (" bi", "knob overlay bi")):
            acts = [action("Mouse Down", "Q-Link", "Data", ""), action("Double Click", "Show Overlay", "Data", ov),
                    action("Enter Pressed", "Show Overlay", "Data", ov)]
            defs.append(("knob cell %s%s" % ("ABCD"[c], kind), component_definition(acts, [
                entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "10ffffff"), ("outlineColour", argb(FOCUS)),
                                            ("backgroundInset", 1.0), ("outlineThickness", 2.0)), B(0, 0, w, h), "No", "Show", "WhenFocussed"),
                entry("knob", "Knob", knob_filmstrip_data("pointer.png", KNOB_F, drag="Vertical"),
                      B(kx - KNOB_BOX / 2, ky - KNOB_BOX / 2, KNOB_BOX, KNOB_BOX), "No", "Show", "Always"),
                entry("value", "Label", label(readout(spec, c), VALUE_SIZE, "horizontallyCentred"),
                      B(gx0 + 1, gy0, gx1 - gx0 - 2, gy1 - gy0), "No", "Show", "Always")], "00000000")))
    for c, col in enumerate(G.columns(spec)):
        for r, par in enumerate(col):
            q = box(G.cell_rect(c, r))
            if par in switches:
                ch.append(entry(par, "Button", button_data("switch_%d%d_on.png" % (c, r), "switch_%d%d_off.png" % (c, r), 1, 1), q,
                                "Yes", "Show", "Always", remap=[("Data", HD(par))]))
            else:
                ch.append(entry(par, "knob cell %s%s" % ("ABCD"[c], " bi" if par in bipolar else ""), DATA, q, "Yes", "Show", "Always", remap=[("Data", HD(par))]))
    used = {e_type for e_type in (("knob cell %s%s" % ("ABCD"[c], " bi" if n in bipolar else "")) for c, col in enumerate(G.columns(spec)) for n in col if n not in switches)}
    defs = [d for d in defs if d[0] in used]
    defs.append(("knob overlay", overlay_component("KnobOverlay", knob_overlay_data(False), "ff1c1a18")))
    defs.append(("knob overlay bi", overlay_component("KnobOverlay", knob_overlay_data(True), "ff1c1a18")))
    tab = obj(("version", 1), ("tabName", spec["name"].upper()[:8]), ("fnKeyIndex", 0), ("fnKeySubIndex", 0),
              ("componentDefinition", component_definition([], ch, "ffd2cbbc", bg_image="bg.png")), ("qlinkBoundsData", qrects()))
    words = [obj(("key", HD(n)), ("value", list(v))) for n, v in choices.items()] + [obj(("key", HD(n)), ("value", ["Off", "On"])) for n in sorted(switches, key=lambda n: P[n])]
    local = [obj(("key", k), ("value", v)) for k, v in defs]
    return obj(("pageData", obj(("version", 1),
                                ("componentDefinitions", obj(("version", 2), ("importFiles", []), ("localComponentDefinitions", local))),
                                ("replacementStrings", words), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
                                ("tabs", [tab]))))


def build_qlinks(spec, P):
    m = {13 + c - 4 * r: P[n] for c, names in enumerate(G.columns(spec)) for r, n in enumerate(names)}
    q = Obj(("Q-Link %d" % i, m[i]) for i in range(1, 17))
    page = obj(("Tab", 1), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", q))
    return obj(("version", 4), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("Screen Mode Q-Links", obj(("version", 4), ("map", [page]))), ("Program Mode Q-Links", q))


# ------------------------------------------------------------------------------------------------------ previews
def preview(spec, A, params, switches, frames):
    by = {p["name"]: p for p in params}
    im = A["bg.png"].convert("RGBA")
    px = G.PAD[0] + by[spec["pad"]["x"]]["default"] * (G.PAD[2] - G.PAD[0])
    py = G.PAD[3] - by[spec["pad"]["y"]]["default"] * (G.PAD[3] - G.PAD[1])
    im.alpha_composite(A["puck.png"], (int(px - PUCK / 2), int(py - PUCK / 2)))
    d = ImageDraw.Draw(im)
    f = font("TitilliumWeb-Bold.ttf", round(VALUE_SIZE * 0.76))
    for c, col in enumerate(G.columns(spec)):
        for r, par in enumerate(col):
            cell, p = G.cell_rect(c, r), by[par]
            if par in switches:
                im.paste(A["switch_%d%d_%s.png" % (c, r, "on" if p["default"] >= 0.5 else "off")], cell[:2])
                continue
            q = G.parts(cell)
            k = int(round(p["default"] * (KNOB_F - 1)))
            im.alpha_composite(A["pointer.png"].crop((0, k * KNOB_BOX, KNOB_BOX, (k + 1) * KNOB_BOX)),
                               (int(q["knob"][0] - KNOB_BOX / 2), int(q["knob"][1] - KNOB_BOX / 2)))
            g = q["window"]
            for s in (p["choices"] or []) if p["kind"] == "choice" else [p["display"]]:
                if f.getlength(s) > g[2] - g[0] - 4:
                    print("lab_skin: WARNING: '%s' is too wide for the read-out of %s" % (s, par))
            d.text(((g[0] + g[2]) / 2, (g[1] + g[3]) / 2), p["display"], font=f, fill=readout(spec, c), anchor="mm")
    if frames:
        for i, q in enumerate(qrects()):
            x, y, w, h = map(int, q.split())
            d.rounded_rectangle([x, y, x + w, y + h], 6, outline=(224, 48, 60, 255), width=3 if i == 0 else 2)
    return im.convert("RGB")


def run(spec):
    ap = argparse.ArgumentParser()
    ap.add_argument("params")
    ap.add_argument("out")
    ap.add_argument("--preview")
    a = ap.parse_args()
    with open(a.params, encoding="utf-8") as f:
        params = json.load(f)["params"]
    P = {p["name"]: p["index"] for p in params}
    cols = G.columns(spec)
    shown = [n for c in cols for n in c]
    if len(shown) != 16 or len(set(shown)) != 16 or any(len(c) != 4 for c in cols):
        sys.exit("lab_skin: the page needs sixteen different controls in four columns of four")
    if sorted(shown) != sorted(P):
        sys.exit("lab_skin: the page and the plugin disagree: %s" % sorted(set(shown) ^ set(P)))
    for axis in ("x", "y"):
        if spec["pad"][axis] not in P:
            sys.exit("lab_skin: pad %s is not a parameter" % axis)
    switches = {p["name"] for p in params if p["kind"] == "bool"}
    choices = {p["name"]: p["choices"] for p in params if p["kind"] == "choice"}
    for col in cols:                                        # house rule: knobs above switches
        kinds = [n in switches for n in col]
        if kinds != sorted(kinds):
            sys.exit("lab_skin: in column %s a switch sits above a knob" % col)
    bipolar = set(spec.get("bipolar", ())) | {"Level"}
    if os.path.isdir(a.out):
        shutil.rmtree(a.out)
    os.makedirs(a.out)
    with open(os.path.join(CHASSIS, "layout.json"), encoding="utf-8") as f:
        if json.load(f) != json.loads(json.dumps(G.layout(spec, params))):
            sys.exit("lab_skin: tools/chassis is out of date: run tools/lab_paint.py, then tools/lab_plates.py in Blender")
    bg = Image.open(os.path.join(CHASSIS, "plate.png")).convert("RGBA")
    A = {"puck.png": puck_img(), "pointer.png": pointer_strip()}
    if switches:                                            # both pictures of a key are cut from the two baked plates
        lit = Image.open(os.path.join(CHASSIS, "plate_lit.png")).convert("RGB")
        for c, col in enumerate(cols):
            for r, n in enumerate(col):
                if n in switches:
                    A["switch_%d%d_off.png" % (c, r)] = bg.convert("RGB").crop(G.cell_rect(c, r))
                    A["switch_%d%d_on.png" % (c, r)] = lit.crop(G.cell_rect(c, r))
    bg.alpha_composite(pad_bed(spec), G.PAD[:2])
    A["bg.png"] = bg.convert("RGB")
    for n, im in A.items():
        im.save(os.path.join(a.out, n), optimize=True)
    for n, j in (("TUI.json", build_tui(spec, P, switches, bipolar, choices)), ("Q-Links.json", build_qlinks(spec, P))):
        with open(os.path.join(a.out, n), "w", encoding="utf-8", newline="\n") as f:
            f.write(dump_json(j) + "\n")
    if a.preview:
        os.makedirs(a.preview, exist_ok=True)
        for old in os.listdir(a.preview):
            if old.endswith(".png"):
                os.remove(os.path.join(a.preview, old))
        tab = spec["name"].upper()[:8]
        preview(spec, A, params, switches, True).save(os.path.join(a.preview, "%s - %s.png" % (spec["name"], tab)))
        preview(spec, A, params, switches, False).save(os.path.join(a.preview, "%s - %s (clean).png" % (spec["name"], tab)))
    size = sum(os.path.getsize(os.path.join(a.out, n)) for n in os.listdir(a.out))
    print("lab_skin: %s, %d files, %.1f MB on disk" % (spec["name"], len(os.listdir(a.out)), size / 1e6))
