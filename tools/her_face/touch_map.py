"""Copied from XiaomanHID (tools/face_bake/touch_map.py, GPLv3, the owner's) for the timer's round (ADR-036).

Where on her each spot of the screen is, in words, for the board to tell a touch (ADR-008).

From her layer set at rest, placed as on the panel: each spot is the part of her drawn on top there (her hair, her
left eye, her nose...); her hair above her face is the top of her head, and over her face her bangs. Her face skin is
divided by its features: her forehead above her brows, beside her eyes down to their lower lids, her cheeks beside
her nose down to her mouth, her chin below it. Her left is the viewer's
right. A spot where nothing of her is drawn is the screen beside her. Her head's small turn is left out.

The map is a grid of CELL px squares, written into her pack as a text entry `<layout>/touch`:
    cell 4
    place your forehead            (one line a place, numbered from 0 in order)
    ...
    row 3 12 0 40 ...              (one line a grid row: runs of place number and count)
"""

import numpy as np
from PIL import Image

CELL = 4                    # px a grid square, on the panel
FILL = 2                    # grid squares a gap inside her is filled across (the edges of her nose and lips)
BESIDE = "the screen beside you"
BODY = ("topwear", "neckwear", "objects", "rest", "bottomwear", "handwear")


def label_map(folder, spec, place):
    """The part of her drawn on top at each panel pixel, at rest: an array of part names ('' where nothing is)."""
    L, (W, H) = spec["layers"], place["panel"]
    k, t = place["k"], place["t"]
    ys, xs = np.mgrid[0:H, 0:W]
    label = np.full((H, W), "", object)
    for part in spec["order"]:
        for key in [q for q in L if q == part or q in (f"{part}_calm", f"{part}_calm_L", f"{part}_calm_R")]:
            x, y, w, h = L[key]
            a = np.asarray(Image.open(folder / f"{key}.png"))[..., 3]
            lx = ((xs + 0.5 - (x * k + t[0])) / k).astype(int)
            ly = ((ys + 0.5 - (y * k + t[1])) / k).astype(int)
            inside = (lx >= 0) & (lx < w) & (ly >= 0) & (ly < h)
            solid = np.zeros((H, W), bool)
            solid[inside] = a[ly[inside], lx[inside]] > 64
            label[solid] = part
    return label


def words_map(folder, spec, place):
    """Each panel pixel's place on her, in words."""
    L = spec["layers"]
    k, t = place["k"], place["t"]
    label = label_map(folder, spec, place)
    H, W = label.shape
    box = lambda key: (L[key][0] * k + t[0], L[key][1] * k + t[1],
                       (L[key][0] + L[key][2]) * k + t[0], (L[key][1] + L[key][3]) * k + t[1])
    brow_y = max(box("brow_calm_L")[3], box("brow_calm_R")[3])
    eye_y = max(box("eyelash_calm_L")[3], box("eyelash_calm_R")[3])
    mouth_y = box("mouth_calm")[3]
    nose = box("nose")
    mid = (nose[0] + nose[2]) / 2
    fx0, fy0, fx1, _ = box("face")
    ys, xs = np.mgrid[0:H, 0:W]
    side = np.where(xs > mid, "left", "right")         # her left is the viewer's right
    words = np.full((H, W), BESIDE, object)

    def put(where, text):
        """`text` there; with {side}, her left or right"""
        if "{side}" in text:
            for s_ in ("left", "right"):
                words[where & (side == s_)] = text.format(side=s_)
        else:
            words[where] = text

    skin = label == "face"
    put(skin & (ys < brow_y), "your forehead")
    put(skin & (ys >= brow_y) & (ys < eye_y + 4), "beside your {side} eye")
    put(skin & (ys >= eye_y + 4) & (ys < mouth_y + 4), "your {side} cheek")
    put(skin & (ys >= mouth_y + 4), "your chin")
    put(label == "nose", "your nose")
    put(label == "mouth", "your lips")
    put(label == "neck", "your neck")
    put(label == "headwear", "your hair ornament")
    put(np.isin(label, ["eyewhite", "iris", "eyelash"]), "your {side} eye")
    put(label == "brow", "your {side} eyebrow")
    put(np.isin(label, ["ears", "earwear"]), "your {side} ear")
    hair = (label == "front_hair") | (label == "back_hair")
    over_face = (xs > fx0) & (xs < fx1)
    put(hair, "your hair")
    put(hair & over_face & (ys < fy0), "the top of your head")
    put((label == "front_hair") & over_face & (ys >= fy0) & (ys < eye_y), "your bangs")
    body = np.isin(label, BODY)
    chest = body & (np.abs(xs - mid) < (fx1 - fx0) * 0.45)
    put(chest, "your chest")
    put(body & ~chest, "your {side} shoulder")
    return words


def grid(words):
    """The words at CELL px squares (each square's middle), gaps inside her filled from beside them: place names and
    the grid of their numbers."""
    H, W = words.shape
    cells = words[CELL // 2::CELL, CELL // 2::CELL]
    places = sorted(set(cells.ravel()) - {BESIDE})
    places.insert(0, BESIDE)
    g = np.vectorize(places.index)(cells)
    # A gap inside her (between squares of her on both sides, across or down) takes a neighbour's place, FILL squares
    # deep: the soft edges of her nose and lips. The screen beside her stays
    her = g != 0
    enclosed = np.zeros_like(her)
    for axis in (0, 1):
        before = np.maximum.accumulate(her, axis=axis)
        after = np.flip(np.maximum.accumulate(np.flip(her, axis), axis=axis), axis)
        enclosed |= before & after
    for _ in range(FILL):
        out = g.copy()
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            n = np.roll(np.roll(g, dy, 0), dx, 1)
            out = np.where((out == 0) & (n != 0), n, out)
        g = np.where((g == 0) & enclosed, out, g)
    return places, g


def text(places, g):
    lines = [f"cell {CELL}"] + [f"place {p}" for p in places]
    for row in g:
        runs, start = [], 0
        for i in range(1, len(row) + 1):
            if i == len(row) or row[i] != row[start]:
                runs += [str(row[start]), str(i - start)]
                start = i
        lines.append("row " + " ".join(runs))
    return ("\n".join(lines) + "\n").encode()


def picture(places, g, size):
    """The map as a picture, each place in its own colour with its name, for looking at."""
    from PIL import ImageDraw
    rng = np.random.default_rng(7)
    colours = rng.integers(70, 250, (len(places), 3)).astype(np.uint8)
    colours[0] = (30, 30, 30)
    img = Image.fromarray(colours[g]).resize(size, Image.NEAREST)
    d = ImageDraw.Draw(img)
    for i, p in enumerate(places):
        ys, xs = np.nonzero(g == i)
        if len(xs):
            d.text((np.median(xs) * CELL - 24, np.median(ys) * CELL - 5), p.replace("your ", ""), fill="black")
    return img
