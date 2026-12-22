"""Bake her face for the shot timer (ADR-036, 36.10): her layer set at the round's pixels into one file, written to
her partition by idf.py flash (devices/timer/main/skins, whose README has her terms). The timer composes her
layers (devices/timer/main/her/face_layers.c). Copied from XiaomanHID's tools/face_bake/bake_board.py (GPLv3, the
owner's), whose layer sets it reads: her pictures stay there.

One layout, the round (466 x 466): her portrait layout's placement, cut to her head as the boards draw it
(boards/her_motion.py's HEAD) and scaled to the round.

usage (repo venv):  venv/Scripts/python.exe tools/her_face/bake_her.py claude|deepseek [--xiaoman DIR] [--preview]
Writes devices/timer/main/skins/<name>.bin; --preview also draws her calm face into packs/<name>_round.png
and her touch map (touch_map.py, copied from XiaomanHID too) beside it.
"""

import json
import pathlib
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import animation
import touch_map

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "packs"                        # the previews, not tracked
SKINS = HERE.parents[1] / "devices" / "timer" / "main" / "skins"
XIAOMAN = pathlib.Path(next((a.split("=", 1)[1] for a in sys.argv if a.startswith("--xiaoman=")), r"C:\workspace\XiaomanHID"))
CHARACTERS = XIAOMAN / "tools" / "face_bake" / "characters"
animation.CHARACTERS = CHARACTERS
# Where Xiaoman's eyes are on the canvas the layouts are measured on (the middle between them) and how far apart: every
# girl is placed with her eyes there, at that size, before fit() moves her to keep her picture's cut sides off the panel
EYES_AT, EYES_APART = (428.25, 386.0625), 192.75766035361602
LANDSCAPE, PORTRAIT = (456, 280), (280, 456)              # the panel as LVGL sees it after rotation
PORTRAIT_LAYOUT = {"panel": PORTRAIT, "cx": 450, "cy": 525, "s": .58}
ROUND = (466, 466)
LAYOUTS = {"round": {"panel": ROUND}}
# Where her head is in a portrait frame: a square around her face, (left, top, side), per girl, as the boards cut it
HEAD_SQUARE = {"claude": (0, 100, 280), "deepseek": (0, 110, 280), "xiaoman": (0, 100, 280)}
FORMAT_RGB565, FORMAT_RGB565A8 = 0, 1


def rgb565(rgb):
    a = rgb.astype(np.uint16)
    return ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)


FORMAT_TEXT, FORMAT_RUNS = 2, 3
# The composer's order of what it draws (face_layers.c, items_of), back to front, by the start of a layer's name
DRAW_ORDER = ("back", "body", "face", "nose", "face_", "eyewhite_", "iris_", "eyelash_", "brow_", "mouth_",
              "front_hair", "headwear")
ALWAYS = ("body", "face", "headwear")    # drawn in every state, unmoved but by her head's turn: what may hide others
KEEP_WHOLE = ("eyewhite_", "iris_", "front_hair")  # stored whole: an eye white clips its iris, which glides; her bangs
                                                   # bend
PACK_VERSION = 4        # 4: her wardrobe (ADR-013), stored last (3: no wardrobe)
OPAQUE, TURN_Y_SHARE = 250, 0.6          # face_layers.c: a pixel this opaque is copied, hiding what is under it


def draw_place(key):
    key = key.split("@")[0]                 # a wardrobe item (body@sailor, headwear@hairclip) is drawn where its kind is
    for i, p in enumerate(DRAW_ORDER):
        for q in (p if isinstance(p, tuple) else (p,)):
            if key == q or (q.endswith("_") and key.startswith(q)):
                return i
    raise ValueError(key)


def lround(v):
    return np.floor(np.abs(v) + 0.5) * np.sign(v)


def reach(d_a, d_b, t):
    """How far apart two layers moved by a turn (d_a, d_b: px for a full turn) can be, the turn reaching t: whole
    pixels, as the board rounds each, and one more for any difference in rounding."""
    u = np.linspace(-t, t, 4001)
    return int(np.abs(lround(u * d_a) - lround(u * d_b)).max()) + 1


def eroded(mask, rx, ry):
    """Where mask holds over the whole box (2rx+1 by 2ry+1) around each pixel; outside it, nowhere."""
    m = np.pad(mask, ((ry + 1, ry), (rx + 1, rx))).astype(np.int32)
    c = m.cumsum(0).cumsum(1)
    h, w = mask.shape
    box = (c[2 * ry + 1:2 * ry + 1 + h, 2 * rx + 1:2 * rx + 1 + w] - c[:h, 2 * rx + 1:2 * rx + 1 + w]
           - c[2 * ry + 1:2 * ry + 1 + h, :w] + c[:h, :w])
    return box == (2 * rx + 1) * (2 * ry + 1)


def encode_runs(rgb, alpha):
    """A layer as runs of each row, the empty pixels not stored: a table of where each row's runs start (h + 1 32-bit
    offsets), then each run as its x and length (16 bits each, the length's top bit set if it is soft), its RGB565,
    and for a soft one its alpha, padded to an even length. Solid runs (alpha 255) are copied whole by the board; a
    solid stretch shorter than SOLID_MIN between soft pixels, or a gap of one empty pixel, is kept in the soft run."""
    SOLID_MIN = 8
    h, w = alpha.shape
    rows, body = [], bytearray()
    for y in range(h):
        rows.append(len(body))
        a = alpha[y]
        kind = np.where(a == 0, 0, np.where(a == 255, 2, 1))    # 0 empty, 1 soft, 2 solid
        edges = np.concatenate(([0], np.flatnonzero(np.diff(kind)) + 1, [w]))
        runs = [[int(kind[e0]), int(e0), int(e1)] for e0, e1 in zip(edges[:-1], edges[1:])]   # [kind, start, end]
        # A one-pixel gap between stored pixels, and a short solid stretch next to a soft one, become soft
        for i, r in enumerate(runs):
            inside = 0 < i < len(runs) - 1
            if r[0] == 0 and inside and r[2] - r[1] == 1:
                r[0] = 1
            elif r[0] == 2 and r[2] - r[1] < SOLID_MIN and any(
                    0 <= j < len(runs) and runs[j][0] == 1 for j in (i - 1, i + 1)):
                r[0] = 1
        merged = []
        for r in runs:
            if merged and merged[-1][0] == r[0] and merged[-1][2] == r[1]:
                merged[-1][2] = r[2]
            else:
                merged.append(list(r))
        for kind_, x0, x1 in merged:
            if kind_ == 0:
                continue
            n = x1 - x0
            body += struct.pack("<HH", x0, n | (0x8000 if kind_ == 1 else 0))
            body += rgb[y, x0:x1].astype("<u2").tobytes()
            if kind_ == 1:
                body += a[x0:x1].tobytes() + (b"\0" if n & 1 else b"")
    rows.append(len(body))
    table = 4 * (h + 1)
    return np.array(rows, "<u4").__add__(table).astype("<u4").tobytes() + bytes(body)
BACK = {"back_hair", "ears", "earwear"}       # behind her face, turning with her head
BODY = {"rest", "neck", "topwear", "neckwear", "objects"}   # behind her face, still
HEAD = ("ears", "earwear", "headwear")       # what makes her head's width: kept on the panel where it can be
CROWN = ("headwear", "front_hair", "back_hair")  # what makes the top of her head
HEAD_ROOM = 10      # panel px above her head when she is placed by it


def cut_edges(spec, folder):
    """The sides of her picture where it is cut (a layer reaches that side of the set with solid pixels): her hair or
    clothes end there, so the panel must not show that side."""
    L = spec["layers"]
    x0, y0 = min(v[0] for v in L.values()), min(v[1] for v in L.values())
    x1, y1 = max(v[0] + v[2] for v in L.values()), max(v[1] + v[3] for v in L.values())
    cut = set()
    for key, (x, y, w, h) in L.items():
        sides = {"left": (x == x0, lambda a: a[:, 0]), "right": (x + w == x1, lambda a: a[:, -1]),
                 "top": (y == y0, lambda a: a[0]), "bottom": (y + h == y1, lambda a: a[-1])}
        if any(hit for hit, _ in sides.values()):
            a = np.asarray(Image.open(folder / f"{key}.png"))[..., 3]
            cut |= {side for side, (hit, edge) in sides.items() if hit and (edge(a) > 128).sum() >= 8}
    return (x0, y0, x1, y1), cut


def fit(spec, folder, f, off, layouts):
    """Her own size and place for one orientation's layouts (they share it: the board moves between them by the layouts'
    own numbers): her eyes where Xiaoman's are (f, off), in portrait made smaller if her head is wider than its panel (her
    eyes kept where they are: her head's widest things may be on one side only, as Claude-chan's flower), and larger and moved where a cut side of her picture would show. Where, made smaller, her eyes'
    place would leave a band above her head in the layout that shows the most of her, she is placed by her head
    instead: its top HEAD_ROOM below that layout's top (a closer layout crops it), and made larger, her head's sides
    cropped, until her picture reaches past the panel wherever it is cut. Returns f and off, for
    canvas = layer * f + off."""
    L = spec["layers"]
    (px0, py0, px1, py1), cut = cut_edges(spec, folder)
    head = [q for q in HEAD if q in L]
    hx0 = min(L[q][0] for q in head) if head else px0
    hx1 = max(L[q][0] + L[q][2] for q in head) if head else px1
    top = min(L[q][1] for q in CROWN if q in L)
    mid = eye_frame(spec)[0]
    eyes = mid * f + off                                 # where her eyes are on the canvas
    widest = max(layouts, key=lambda l: l["s"] / l["panel"][0])
    # In portrait her whole head's width fits; in landscape every girl's face is as wide as Xiaoman's, her head's sides
    # cropped where wider (the owner, 2026-12-12: DeepSeek-chan made smaller for her ears looked smaller than the others)
    if widest["panel"] == LANDSCAPE:
        g = face_wide() / L["face"][2] if "face" in L else f
    else:
        g = min(f, widest["panel"][0] / (widest["s"] * (hx1 - hx0)))
    most = min(layouts, key=lambda l: l["s"])            # the layout that shows the most of her
    for _ in range(200):
        # Each cut side off the panel by what a turn moves her picture: an interval of off per axis
        lo, hi = np.array([-np.inf, -np.inf]), np.array([np.inf, np.inf])
        for l in layouts:
            s, c, size = l["s"], np.array([l["cx"], l["cy"]]), np.array(l["panel"])
            b = abs(spec["depth"]["back_hair"]) * spec["turn_px"] * g * s + 1
            # panel = (layer * g + off - c) * s + size / 2
            for axis, (side0, side1, p0, p1) in enumerate((("left", "right", px0, px1), ("top", "bottom", py0, py1))):
                if side0 in cut:
                    hi[axis] = min(hi[axis], (-b - size[axis] / 2) / s + c[axis] - p0 * g)
                if side1 in cut:
                    lo[axis] = max(lo[axis], (size[axis] + b - size[axis] / 2) / s + c[axis] - p1 * g)
        if not (lo <= hi).all():
            g *= 1.01                                    # her picture too small to hide its cut sides: larger
            continue
        off = eyes - mid * g                             # her eyes where Xiaoman's are, also across when made smaller
        off = np.minimum(np.maximum(off, lo), hi)
        # Where the top of her head is in the layout that shows the most of her (panel y = (y * g + off - cy) * s + h / 2)
        head_top = (top * g + off[1] - most["cy"]) * most["s"] + most["panel"][1] / 2
        if g >= f or head_top <= HEAD_ROOM or most["panel"] == LANDSCAPE:
            return g, off
        # A band above her head: placed by her head instead, made larger until her picture reaches past the panel
        off[1] = (HEAD_ROOM - most["panel"][1] / 2) / most["s"] + most["cy"] - top * g
        if lo[1] <= off[1] <= hi[1]:
            return g, off
        g = min(g * 1.01, f)
    raise ValueError("no size hides the cut sides of her picture")


def face_wide():
    """How wide Xiaoman's face (her `face` layer) is on the canvas, where her eyes are EYES_APART apart"""
    spec = json.loads((CHARACTERS / "xiaoman" / "layers" / "layers.json").read_text(encoding="utf-8"))
    return spec["layers"]["face"][2] * EYES_APART / eye_frame(spec)[1]


def eye_frame(spec):
    """Where her eyes are on her layer set: the middle between them, their distance."""
    L = spec["layers"]
    (a0, a1, aw, ah), (b0, b1, bw, bh) = L["eyelash_calm_L"], L["eyelash_calm_R"]
    left, right = np.array([a0 + aw / 2, a1 + ah / 2]), np.array([b0 + bw / 2, b1 + bh / 2])
    return (left + right) / 2, np.linalg.norm(right - left)


def placements(name, spec):
    """Where her layer set goes on each layout's panel: panel px = layer px * k + t; how far a full turn moves a layer
    of depth 1 (turn, panel px); how far past the panel's edges a layer is kept (margin)."""
    folder = CHARACTERS / name / "layers"
    mid, dist = eye_frame(spec)
    f = EYES_APART / dist                                # layer-set pixels to canvas pixels
    off = np.array(EYES_AT) - mid * f
    L = PORTRAIT_LAYOUT
    f_, off_ = fit(spec, folder, f, off, [L])            # her place in portrait, as XiaomanHID has her
    k = f_ * L["s"]
    t = (off_ - np.array([L["cx"], L["cy"]])) * L["s"] + np.array(L["panel"]) / 2
    x, y, side = HEAD_SQUARE[name]                       # that square of the portrait panel is the round
    g = ROUND[0] / side
    k, t = k * g, (t - np.array([x, y])) * g
    # Her face in the middle of the round (the owner, 2026-12-22): her nose at its centre, at the boards' size
    nx, ny, nw, nh = spec["layers"]["nose"]
    t = t + np.array(ROUND) / 2 - (np.array([nx + nw / 2, ny + nh / 2]) * k + t)
    turn = spec["turn_px"] * k
    return {"round": {"panel": ROUND, "k": k, "t": t, "turn": turn, "margin": int(np.ceil(turn)) + 2}}


def load_wardrobe(name):
    """Her wardrobe (ADR-013), as make_layers.py --wardrobe built it: item: its wardrobe.json entry, with its layers
    and their folder. Empty for a character with none"""
    folder = CHARACTERS / name / "wardrobe"
    if not (folder / "wardrobe.json").exists():
        return {}
    out = {}
    for item, v in json.loads((folder / "wardrobe.json").read_text(encoding="utf-8")).items():
        if v.get("own"):
            out[item] = {**v, "layers": {}}
        elif v["kind"] == "makeup" and not (folder / item / "layers.json").exists():
            print(f"{name}: the look {item} has no layers yet (make_layers.py {name} --wardrobe {item}): left out")
        elif v["kind"] in ("outfit", "accessory", "makeup"):
            if not (folder / item / "layers.json").exists():
                raise SystemExit(f"{name}: {item} has no layers: make_layers.py {name} --wardrobe {item}")
            out[item] = {**v, "folder": folder / item,
                         "layers": json.loads((folder / item / "layers.json").read_text(encoding="utf-8"))["layers"]}
    return out


def bake_layers(name, preview):
    """Pack version 4: per layout, each layer at the panel's scale (RGB565 then A8), with its depth for the turn (the
    board composes her picture for the move between layouts too); where her eyes are and how far a full turn
    moves a layer (`<layout>/meta`); where on her each spot of the screen is, in words (`<layout>/touch`, touch_map.py);
    and her expressions as states of the layers (`expressions`); her wardrobe (ADR-013), if she has one: each outfit
    as her body (`<layout>/body@<item>`), each accessory as what she wears on her head (`<layout>/headwear@<item>`),
    and the list of them (`wardrobe`), stored last. A layer may reach past
    the panel's edge by what a turn can move it, so x and y are signed."""
    folder = CHARACTERS / name / "layers"
    spec = json.loads((folder / "layers.json").read_text(encoding="utf-8"))
    place = placements(name, spec)
    anim = animation.load(name)
    missing = animation.check(anim, spec["layers"])
    if missing:
        raise SystemExit("Her layer set lacks what her animation uses:\n  " + "\n  ".join(missing))
    drawn = animation.drawn(anim)
    reach_x, reach_y = animation.turn_reach(anim)
    dead = sorted(k_ for k_ in spec["layers"] if k_.startswith(animation.STATE_LAYERS) and k_ not in drawn)
    if dead:
        print(f"{name}: no state draws {', '.join(dead)}: left out")
    depth_of = lambda key: spec["depth"].get(next((p for p in sorted(spec["depth"], key=len, reverse=True)
                                                   if key.split("@")[0] == p or key.startswith(p + "_")), ""), 0)
    wardrobe = {}                                        # her own clothes only: the timer has no wardrobe
    order = {p: i for i, p in enumerate(spec["order"])}

    OUT.mkdir(parents=True, exist_ok=True)
    images = []                                          # (name, x, y, w, h, format, depth, bytes)
    for layout, L in LAYOUTS.items():
        size = L["panel"]
        k, t, turn, margin = (place[layout][q] for q in ("k", "t", "turn", "margin"))
        def on_panel_scale(path, x, y, w, h):
            """A layer of the set at the panel's scale, cut to the panel: (x, y, RGBA), or None off it"""
            img = Image.open(path).convert("RGBA")
            x0, y0 = x * k + t[0], y * k + t[1]
            # Resampled onto the panel's own pixel grid at its exact place and size: the whole panel pixels it covers,
            # each from the part of the layer under it (the layer padded so the edges sample nothing)
            px, py = int(np.floor(x0)), int(np.floor(y0))
            sw, sh = int(np.ceil(x0 + w * k)) - px, int(np.ceil(y0 + h * k)) - py
            pad = int(np.ceil(1 / k)) + 2
            padded = Image.new("RGBA", (w + 2 * pad, h + 2 * pad), (0, 0, 0, 0))
            padded.paste(img, (pad, pad))
            box = ((px - x0) / k + pad, (py - y0) / k + pad, (px + sw - x0) / k + pad, (py + sh - y0) / k + pad)
            a = np.asarray(padded.resize((sw, sh), Image.LANCZOS, box=box))
            cx0, cy0 = max(px, -margin), max(py, -margin)
            cx1, cy1 = min(px + sw, size[0] + margin), min(py + sh, size[1] + margin)
            return (cx0, cy0, a[cy0 - py:cy1 - py, cx0 - px:cx1 - px]) if cx1 > cx0 and cy1 > cy0 else None

        def still_of(parts):
            """Her body's parts as one still picture, in the set's order: (x, y, RGBA)"""
            keys = [k_ for k_ in spec["order"] if k_ in parts]
            x0, y0 = min(parts[k_][0] for k_ in keys), min(parts[k_][1] for k_ in keys)
            x1 = max(parts[k_][0] + parts[k_][2].shape[1] for k_ in keys)
            y1 = max(parts[k_][1] + parts[k_][2].shape[0] for k_ in keys)
            still = Image.new("RGBA", (x1 - x0, y1 - y0), (0, 0, 0, 0))
            for k_ in keys:
                bx, by, a = parts[k_]
                still.alpha_composite(Image.fromarray(a), (bx - x0, by - y0))
            return x0, y0, np.asarray(still)

        scaled = {}                                      # key: (x, y, RGBA) at the panel's scale, cut to the panel
        for key, (x, y, w, h) in spec["layers"].items():
            if key in dead:
                continue
            e = on_panel_scale(folder / f"{key}.png", x, y, w, h)
            if e is not None:
                scaled[key] = e

        # What turns with her head behind her face (her back hair, her ears) as one opaque picture, on black over all
        # she covers: at the panel's scale a turn moves these parts by under 2 px, so they move together, by the back
        # hair's depth. Her body, which does not turn, is one picture over it (none of her ears lies on her body)
        back = [k_ for k_ in spec["order"] if k_ in BACK and k_ in scaled]
        body = [k_ for k_ in spec["order"] if k_ in BODY and k_ in scaled]
        x0 = min(scaled[k_][0] for k_ in back + body); y0 = min(scaled[k_][1] for k_ in back + body)
        x1 = max(scaled[k_][0] + scaled[k_][2].shape[1] for k_ in back + body)
        y1 = max(scaled[k_][1] + scaled[k_][2].shape[0] for k_ in back + body)
        canvas = Image.new("RGBA", (x1 - x0, y1 - y0), (0, 0, 0, 255))
        for k_ in back:
            bx, by, a = scaled.pop(k_)
            canvas.alpha_composite(Image.fromarray(a), (bx - x0, by - y0))
        still = Image.new("RGBA", (x1 - x0, y1 - y0), (0, 0, 0, 0))
        for k_ in body:
            bx, by, a = scaled.pop(k_)
            still.alpha_composite(Image.fromarray(a), (bx - x0, by - y0))
        if body:
            scaled["body"] = (x0, y0, np.asarray(still))
        # Her wardrobe (ADR-013): each outfit is her body as its own picture has it, each accessory what she wears on her
        # head, at the same place and scale as her own layers (every wardrobe picture is her calm one changed, lined up
        # with it). Her own outfit is the body above, under its own name: every outfit is then read alike
        for item, w_ in wardrobe.items():
            if w_.get("own"):
                continue
            parts = {}
            for key, (x, y, w, h) in w_["layers"].items():
                e = on_panel_scale(w_["folder"] / f"{key}.png", x, y, w, h)
                if e is not None:
                    parts[key] = e
            if w_["kind"] == "outfit" and parts:
                scaled[f"body@{item}"] = still_of(parts)
            elif w_["kind"] == "accessory" and "headwear" in parts:
                scaled[f"headwear@{item}"] = parts["headwear"]
            elif w_["kind"] == "makeup":                 # each of her mouths made up, and her skin where it changes
                for key, e in parts.items():
                    scaled[f"{key}@{item}"] = e
        own = next((i for i, w_ in wardrobe.items() if w_.get("own")), None)
        if own is not None and "body" in scaled:
            scaled[f"body@{own}"] = scaled.pop("body")
        back_at = (x0, y0)
        scaled["back"] = (x0, y0, np.asarray(canvas))

        # A face state other than calm (a blush, its nose drawn in) only where it differs from her calm face and nose,
        # drawn over them
        for key in [k_ for k_ in scaled if k_.startswith("face_")]:
            def on_panel(entry):
                c = np.zeros((size[1] + 2 * margin, size[0] + 2 * margin, 4), np.uint8)
                ex, ey, ea = entry
                c[ey + margin:ey + margin + ea.shape[0], ex + margin:ex + margin + ea.shape[1]] = ea
                return c
            # Each seed's skin comes out of see-through a few levels off the calm one everywhere, so the state is
            # kept only where it differs clearly (the blush), fading out where it differs a little
            fa, ca = on_panel(scaled[key]), on_panel(scaled["face"])
            if "nose" in scaled:
                ca = np.asarray(Image.alpha_composite(Image.fromarray(ca), Image.fromarray(on_panel(scaled["nose"]))))
            d = np.abs(fa[..., :3].astype(int) - ca[..., :3].astype(int)).max(axis=2)
            m = np.clip((d - 8) / 16, 0, 1)
            m = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2))) / 255
            fa = fa.copy()
            fa[..., 3] = (fa[..., 3] * m).astype(np.uint8)
            ys, xs = np.nonzero(fa[..., 3] > 2)
            scaled[key] = (xs.min() - margin, ys.min() - margin, fa[ys.min():ys.max() + 1, xs.min():xs.max() + 1])

        # What is never seen: a layer's pixels under a solid part of a layer drawn over it in every state, wherever her
        # head's turn moves the two apart (that part shrunk by how far). Her irises, eye whites and brows glide and
        # her bangs bend, so they are neither cut nor hide others
        depth = {k_: int(round((spec["depth"]["back_hair"] if k_ == "back" else depth_of(k_)) * 1000)) / 1000
                 for k_ in scaled}
        turn_px = float(f"{turn:.2f}")                   # as the meta says it
        W, H = size[0] + 2 * margin, size[1] + 2 * margin
        def on_canvas(k_):
            m = np.zeros((H, W), bool)
            ex, ey, ea = scaled[k_]
            m[ey + margin:ey + margin + ea.shape[0], ex + margin:ex + margin + ea.shape[1]] = ea[..., 3] >= OPAQUE
            return m
        solid = {k_: on_canvas(k_) for k_ in ALWAYS if k_ in scaled}
        outfits = [k_ for k_ in scaled if k_.startswith("body@")]
        if outfits:                                      # her body hides only what every outfit of hers covers
            solid["body"] = np.logical_and.reduce([on_canvas(k_) for k_ in outfits])
            depth["body"] = depth[outfits[0]]          # every outfit is still: the same depth
        cut_px = 0
        for key in list(scaled):
            if key.startswith(("eyewhite_", "iris_", "brow_", "front_hair")):
                continue
            hidden = np.zeros((H, W), bool)
            for f_, m in solid.items():
                if f_ != key and draw_place(f_) > draw_place(key):
                    rx = reach(depth[key] * turn_px, depth[f_] * turn_px, reach_x)
                    ry = reach(depth[key] * turn_px * TURN_Y_SHARE, depth[f_] * turn_px * TURN_Y_SHARE, reach_y)
                    hidden |= eroded(m, rx, ry)
            ex, ey, ea = scaled[key]
            gone = hidden[ey + margin:ey + margin + ea.shape[0], ex + margin:ex + margin + ea.shape[1]] & (ea[..., 3] > 2)
            if gone.any():
                ea = ea.copy()
                ea[gone, 3] = 0
                scaled[key] = (ex, ey, ea)
                cut_px += int(gone.sum())
        print(f"  {layout}: {cut_px} pixels never seen, left out")

        sheet, drawn = None, []
        if preview:                                      # her calm face on the panel, as the board draws it
            sheet = Image.new("RGBA", size, (0, 0, 0, 255))
            sheet.alpha_composite(canvas, (max(back_at[0], 0), max(back_at[1], 0)),
                                  (max(-back_at[0], 0), max(-back_at[1], 0)))
        # In the layer set's order; her body (made from her body's layers and her rest) where her rest is, behind her face
        def place_of(key):                               # a layer's kind's place: front_hair as itself, not "front"
            kind = key.split("@")[0]
            kind = "rest" if kind == "body" else kind
            return order.get(kind, order.get(kind.split("_")[0], 99))
        for key, (cx0, cy0, a) in sorted(scaled.items(), key=lambda kv: place_of(kv[0])):
            ys, xs = np.nonzero(a[..., 3] > 2)
            if not len(xs):
                continue
            a = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
            cx0, cy0 = cx0 + xs.min(), cy0 + ys.min()
            alpha = a[..., 3].copy()
            alpha[alpha <= 2] = 0
            colour = rgb565(a[..., :3]).astype("<u2")
            if key.startswith(KEEP_WHOLE):
                fmt, data = FORMAT_RGB565A8, colour.tobytes() + alpha.tobytes()
            else:
                fmt, data = FORMAT_RUNS, encode_runs(colour, alpha)
            images.append((f"{layout}/{key}", int(cx0), int(cy0), a.shape[1], a.shape[0], fmt,
                           int(round(depth[key] * 1000)), data))
            if sheet is not None and key != "back" and (key in order or "@" in key or key == "body" or key.endswith(("_calm", "_calm_L", "_calm_R"))):
                if key.startswith("iris_"):              # an iris shows only on its eye white
                    white = scaled.get(key.replace("iris_", "eyewhite_"))
                    if white is None:
                        continue
                    a = a.copy()
                    wx, wy, wa = white
                    m = np.zeros(a.shape[:2], np.uint8)
                    ox, oy = wx - cx0, wy - cy0
                    sx0, sy0 = max(ox, 0), max(oy, 0)
                    sx1, sy1 = min(ox + wa.shape[1], a.shape[1]), min(oy + wa.shape[0], a.shape[0])
                    if sx1 > sx0 and sy1 > sy0:
                        m[sy0:sy1, sx0:sx1] = wa[sy0 - oy:sy1 - oy, sx0 - ox:sx1 - ox, 3]
                    a[..., 3] = np.minimum(a[..., 3], m)
                layer = Image.new("RGBA", size, (0, 0, 0, 0))
                layer.paste(Image.fromarray(a), (int(cx0), int(cy0)))
                drawn.append((key, layer))
        if sheet is not None:
            # Her own outfit and nothing on her head, then each wardrobe item worn alone (ADR-013)
            def worn(outfit, accessory, look=None):
                pic = sheet.copy()
                keys = {k_ for k_, _ in drawn}
                for key, layer in drawn:
                    item = key.split("@")[1] if "@" in key else None
                    if item is not None and item not in (outfit, accessory, look):
                        continue
                    if look and item is None and f"{key}@{look}" in keys:
                        continue                         # her own mouth, where the look has one
                    if item == look and key.startswith("mouth_") and key != f"mouth_calm@{look}":
                        continue                         # the look's other mouths
                    pic.alpha_composite(layer)
                return pic
            for item, w_ in wardrobe.items():
                if not w_.get("own"):
                    k_ = w_["kind"]
                    worn(item if k_ == "outfit" else own, item if k_ == "accessory" else None,
                         item if k_ == "makeup" else None).convert("RGB").save(OUT / f"{name}_{layout}@{item}.png")
            sheet = worn(own, None)
        L_ = spec["layers"]
        ex = np.mean([(L_[s][0] + L_[s][2] / 2) for s in ("eyelash_calm_L", "eyelash_calm_R")]) * k + t[0]
        ey = np.mean([(L_[s][1] + L_[s][3] / 2) for s in ("eyelash_calm_L", "eyelash_calm_R")]) * k + t[1]
        meta = f"turn {turn:.2f}\neyes {ex:.0f} {ey:.0f}\n".encode()
        images.append((f"{layout}/meta", 0, 0, 0, 0, FORMAT_TEXT, 0, meta))
        # Where on her each spot of the round is, in words, for a touch (XiaomanHID's ADR-008)
        places, cells = touch_map.grid(touch_map.words_map(folder, spec, place[layout]))
        images.append((f"{layout}/touch", 0, 0, 0, 0, FORMAT_TEXT, 0, touch_map.text(places, cells)))
        if preview:
            touch_map.picture(places, cells, size).save(OUT / f"{name}_{layout}_touch.png")
        if sheet is not None:
            sheet.convert("RGB").save(OUT / f"{name}_{layout}.png")
    # Who she is, for the skin her settings pages wear (ADR-009)
    images.append(("name", 0, 0, 0, 0, FORMAT_TEXT, 0, name.encode()))
    # Her wardrobe (ADR-013), one line an item: its kind, its name, `own` for what she wears unless told otherwise, and
    # what it is in words. Its images (body@<item>, headwear@<item>) are stored last, where the board does not copy
    # them into PSRAM at start: it copies the one she wears when she puts it on
    if wardrobe:
        lines = [f"{w_['kind']} {item}{' own' if w_.get('own') else ''}: {w_['words']}" for item, w_ in wardrobe.items()
                 if w_["kind"] in ("outfit", "accessory", "makeup")]
        images.append(("wardrobe", 0, 0, 0, 0, FORMAT_TEXT, 0, ("\n".join(lines) + "\n").encode()))
    # Her animation, compiled (ADR-007): her expressions, and how she blinks, looks, talks and changes
    for key, text in animation.compile_pack(anim).items():
        images.append((key, 0, 0, 0, 0, FORMAT_TEXT, 0, text.encode()))
    images.sort(key=lambda i: "@" in i[0])          # stable: her wardrobe's images last, after all she always uses

    head = struct.pack("<4sII", b"XFAC", PACK_VERSION, len(images))
    entry = struct.Struct("<32shhHHHhII")
    at = len(head) + entry.size * len(images)
    entries, blobs = [], []
    for img_name, x, y, w, h, fmt, depth, data in images:
        assert len(img_name) < 32, img_name
        at = (at + 3) & ~3
        entries.append(entry.pack(img_name.encode(), x, y, w, h, fmt, depth, at, len(data)))
        blobs.append((at, data))
        at += len(data)
    out = bytearray(at)
    out[:len(head)] = head
    out[len(head):len(head) + entry.size * len(images)] = b"".join(entries)
    for at, data in blobs:
        out[at:at + len(data)] = data
    path = SKINS / f"{name}.bin"
    path.write_bytes(out)
    for layout in LAYOUTS:
        n = [i for i in images if i[0].startswith(layout + "/")]
        print(f"{name} {layout}: {len(n)} images, {sum(len(i[7]) for i in n) / 1024:.0f} KB")
    print(f"{name}: {len(out) / 1024 / 1024:.2f} MB in {path}")


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    who = args[0] if args else "claude"
    if not (CHARACTERS / who / "layers" / "layers.json").exists():
        sys.exit(f"{who} has no layer set: make one (make_seeds.py, make_layers.py)")
    bake_layers(who, "--preview" in sys.argv)
