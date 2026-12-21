"""Her timer moving (ADR-036, 36.10): the timer's screens in the girls' skins as they move, each an animated WebP of
the round screen, for the boards. Her face is XiaomanHID's, moved by its own clock and composer (xh_frames.py, run
with XiaomanHID's Python); the timer's parts (the dial of shots, the petals, the ripples, the words) are drawn here.

    venv/Scripts/python docs/developments_plans/ADR-036-shot_timer/boards/her_motion.py [--xiaoman DIR] [--only NAME]

Writes docs/user_manual/build/motion/<girl>_<screen>.webp, and <girl>_<screen>.png, the frame the board check and a
still board show. Her frames are kept in build/motion/cache, by what made them.

What each screen shows is in timer_boards.py's B10. The rules it keeps: a number that is read stays where Standard
has it and at its size; she is never under a button's word; the run's screen changes only with what was heard (a
shot, the beep), and her own motion is the one thing that moves on its own."""
import argparse
import hashlib
import json
import math
import pathlib
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[3]
OUT = REPO / "docs" / "user_manual" / "build" / "motion"
PLEX = REPO / "devices" / "station" / "main" / "fonts" / "plex" / "IBMPlexSansCondensed-Medium.ttf"
D, R = 466, 233
FPS = 20

# The screen's colours in her skin, by role (timer_boards.TIMER_SKINS): the black, the words, the captions, a
# control's grey, the track, red, her line, and her face's paper
SKIN = {
    "claude": {"bg": "#120e10", "ink": "#fffaf2", "cap": "#dccab0", "grey": "#463b40", "track": "#2c2529",
               "red": "#f2627d", "line": "#ffb36b", "paper": "#2b1d18", "petal": "#ff9a52", "petal_in": "#ffd2a8"},
    "deepseek": {"bg": "#060a18", "ink": "#f5f9ff", "cap": "#c4cde6", "grey": "#2b3150", "track": "#1e2340",
                 "red": "#ff7f92", "line": "#6fe8b4", "paper": "#0f1a3a", "petal": "#6fe8b4", "petal_in": "#d6fff0"},
}
# The timer's own expressions, as the seeds of her parts (XiaomanHID's animation.json writes its own the same way)
EXPRESSIONS = {
    "listen": {"eyeL": "closed", "eyeR": "closed", "brows": "closed", "mouth": "calm", "face": "calm",
               "turn": [0.35, 0.25]},                       # eyes shut, her head tipped a little: listening
    "peek_one": {"eyeL": "closed", "eyeR": "calm", "brows": "calm", "mouth": "calm", "face": "calm",
                 "turn": [0.6, 0.1]},                       # one eye open toward a far beep
    "beep": {"eyeL": "surprised", "eyeR": "surprised", "brows": "surprised", "mouth": "talk_a", "face": "calm",
             "turn": [0, -0.4]},                            # the beep: her eyes open, her mouth with it
    "focus": {"eyeL": "thinking", "eyeR": "thinking", "brows": "calm", "mouth": "calm", "face": "calm",
              "glances": False},
}

IPSC = [1.38, 1.61, 1.84, 2.06, 2.91, 3.14, 3.36, 3.58, 4.27, 4.51, 4.72, 4.95, 6.94, 7.20, 7.43, 7.66, 9.02,
        9.27, 9.49, 9.71, 16.10, 16.39, 16.61, 16.82]
TAG_BG = "#6b5000"                  # the look-here tag: the same in every skin (station_boards.TAG_BG)
TURN_S = 20.0                       # the dial: one turn is 20 s from the beep at 12 o'clock
DIAL_R = 186                        # inside the buttons' words, outside the figures


def font(size):
    return ImageFont.truetype(str(PLEX), size)


def hexrgb(h, a=255):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (a,)


# ---- her frames ------------------------------------------------------------------------------------------------------

def her_frames(args, girl, script, seconds):
    """Her face moving through the script: portrait frames (280 x 456) from XiaomanHID, cached."""
    script = script + [[seconds, "end"]]
    key = hashlib.sha1(json.dumps([girl, script, EXPRESSIONS, FPS]).encode()).hexdigest()[:16]
    folder = OUT / "cache" / f"{girl}_{key}"
    if not (folder / "done").exists():
        job = {"xiaoman": str(args.xiaoman), "girl": girl, "layout": "portrait", "fps": FPS, "seed": 3,
               "script": script, "expressions": EXPRESSIONS, "out": str(folder)}
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "job.json").write_text(json.dumps(job), encoding="utf-8")
        py = pathlib.Path(args.xiaoman) / "venv" / "Scripts" / "python.exe"
        subprocess.run([str(py), str(HERE / "xh_frames.py"), str(folder / "job.json")], check=True)
        (folder / "done").write_text("")
    return [Image.open(p).convert("RGB") for p in sorted(folder.glob("[0-9]*.png"))]


# Where her head is in a portrait frame: a square around her face, (left, top, side), per girl
HEAD = {"claude": (0, 100, 280), "deepseek": (0, 110, 280)}
CLOSE = {"claude": (50, 130, 180), "deepseek": (50, 140, 180)}     # her face alone, for the crown


def disc(frame, box, d):
    x, y, s = box
    img = frame.crop((x, y, x + s, y + s)).resize((d, d), Image.LANCZOS).convert("RGBA")
    mask = Image.new("L", (d * 4, d * 4), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, d * 4 - 1, d * 4 - 1), fill=255)
    img.putalpha(mask.resize((d, d), Image.LANCZOS))
    return img


def full(frame, girl):
    """Her whole head filling the round."""
    x, y, s = HEAD[girl]
    return frame.crop((x, y, x + s, y + s)).resize((D, D), Image.LANCZOS).convert("RGBA")


# ---- the timer's parts -----------------------------------------------------------------------------------------------

def screen(girl):
    return Image.new("RGBA", (D, D), hexrgb(SKIN[girl]["bg"]))


def text(draw, y, words, size, fill, x=R):
    f = font(size)
    w = draw.textlength(words, font=f)
    draw.text((x - w / 2, y), words, font=f, fill=fill)


def number(draw, words, fill):
    text(draw, R - 70 - 4 - 22, words, 140, fill)          # Plex's figures as timer_boards.number() sets them


def polar(r, deg):
    a = math.radians(deg)
    return R + r * math.sin(a), R - r * math.cos(a)


def bubble(img, girl, words, y, size=32, tail=None):
    """Her speech bubble (XiaomanHID's), centred across at y: light, her words dark in it."""
    s = SKIN[girl]
    d = ImageDraw.Draw(img, "RGBA")
    f = font(size)
    w = d.textlength(words, font=f)
    pad, h = 22, round(size * 1.5)
    box = (R - w / 2 - pad, y, R + w / 2 + pad, y + h)
    d.rounded_rectangle(box, radius=h // 2, fill=hexrgb(s["ink"], 238))
    if tail:
        tx = R + tail
        d.polygon([(tx - 12, y + 1), (tx + 12, y + 1), (tx + tail // 6, y - 16)], fill=hexrgb(s["ink"], 238))
    d.text((R - w / 2, y + (h - size * 1.25) / 2), words, font=f, fill=hexrgb(s["bg"]))


def pill(img, girl, words):
    s = SKIN[girl]
    d = ImageDraw.Draw(img, "RGBA")
    d.rounded_rectangle((R - 110, 348, R + 110, 444), radius=48, fill=hexrgb(s["grey"], 235))
    text(d, 348 + 30, words + "  ⌄" if False else words, 32, hexrgb(s["ink"]))
    w = d.textlength(words, font=font(32))
    cx, cy = R + w / 2 + 18, 348 + 50
    d.line([(cx - 9, cy - 5), (cx, cy + 4), (cx + 9, cy - 5)], fill=hexrgb(s["ink"]), width=4, joint="curve")


def battery(img, girl, words="82%"):
    s = SKIN[girl]
    d = ImageDraw.Draw(img, "RGBA")
    w = d.textlength(words, font=font(24))
    d.rounded_rectangle((R - w / 2 - 12, 22, R + w / 2 + 12, 56), radius=17, fill=hexrgb(s["bg"], 200))
    text(d, 24, words, 24, hexrgb(s["cap"]))


def round_off(img):
    mask = Image.new("L", (D * 2, D * 2), 0)
    ImageDraw.Draw(mask).ellipse((0, 0, D * 2 - 1, D * 2 - 1), fill=255)
    out = Image.new("RGBA", (D, D), (0, 0, 0, 0))
    out.paste(img, (0, 0), mask.resize((D, D), Image.LANCZOS))
    return out


def dial(img, girl, shots, upto, pulse=None, track=None):
    """The string as a dial: 12 o'clock is the beep, one turn 20 s; each shot heard a dot on the rim where its time
    falls, the arc from the beep to the newest in her line, the newest ringed as it lands."""
    s = SKIN[girl]
    d = ImageDraw.Draw(img, "RGBA")
    box = (R - DIAL_R, R - DIAL_R, R + DIAL_R, R + DIAL_R)
    if track:           # a faint track over her: drawn whole on its own layer, then laid on at its opacity (PIL's wide
        layer = Image.new("RGBA", (D, D), (0, 0, 0, 0))            # arc overlaps itself, so its alpha would add up)
        ImageDraw.Draw(layer).arc(box, 0, 360, fill=track[:3] + (255,), width=5)
        layer.putalpha(layer.getchannel("A").point(lambda v: v * track[3] // 255))
        img.alpha_composite(layer)
    else:
        d.arc(box, 0, 360, fill=hexrgb(s["track"]), width=5)
    heard = [t for t in shots if t <= upto]
    if heard:
        end = heard[-1] / TURN_S * 360
        d.arc(box, -90, -90 + end, fill=hexrgb(s["line"]), width=5)
    for t in heard:
        x, y = polar(DIAL_R, t / TURN_S * 360)
        d.ellipse((x - 6, y - 6, x + 6, y + 6), fill=hexrgb(s["ink"]))
    if heard and pulse is not None and pulse < 0.5:
        x, y = polar(DIAL_R, heard[-1] / TURN_S * 360)
        r = 8 + 30 * pulse
        d.ellipse((x - r, y - r, x + r, y + r), outline=hexrgb(s["line"], round(255 * (1 - pulse * 2))), width=3)


def petal(d, girl, cx, cy, deg, size, colour, inner, opa=255):
    """One of her petals (Claude: a flower's; DeepSeek: a drop of the sea), pointing out from the centre."""
    a = math.radians(deg)
    ux, uy = math.sin(a), -math.cos(a)
    px, py = -uy, ux
    if girl == "deepseek":
        r = size * 0.42
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=hexrgb(colour, opa))
        d.ellipse((cx - r * 0.45 + ux * 0, cy - r * 0.75, cx - r * 0.05, cy - r * 0.35), fill=hexrgb(inner, opa))
        return
    pts = []
    for i in range(24):
        t = i / 23
        along = (t - 0.5) * size
        half = math.sin(math.pi * t) * size * 0.28
        pts.append((along, half))
    pts += [(a2, -h) for a2, h in reversed(pts)]
    d.polygon([(cx + ux * a2 + px * h, cy + uy * a2 + py * h) for a2, h in pts], fill=hexrgb(colour, opa))
    d.line([(cx - ux * size * 0.3, cy - uy * size * 0.3), (cx + ux * size * 0.3, cy + uy * size * 0.3)],
           fill=hexrgb(inner, opa), width=2)


GARLAND_R, CLASP, OPEN = 176, 24, 50   # her wreath: on the time ring's radius, over the top from 230 degrees round
                                        # to 130, her face its clasp at 12 o'clock, open at the foot for the menu


def wreath_at(k, n):
    """The k-th of n places on the wreath, read from its lower left end, over the top, to its lower right end."""
    side = (180 - OPEN) - CLASP                     # each side of the clasp, in degrees
    u = (k + 0.5) / n * 2 * side
    return (180 + OPEN + u) % 360 if u < side else CLASP + (u - side)


def wreath_from_her(i, n):
    """The i-th place counted from her clasp outward, right and left by turns: the time left goes from the ends."""
    side = (180 - OPEN) - CLASP
    j, right = divmod(i, 2)
    off = (j + 0.5) / (n / 2) * side
    return CLASP + off if right == 0 else 360 - CLASP - off


def petal_ring(img, girl, left, total, red=False, fall=None):
    """The time left as her wreath: a petal for every 3 s lying along it, the wreath closing in on her from both ends
    as the time runs; the petal whose 3 s ran out drifts down."""
    s = SKIN[girl]
    d = ImageDraw.Draw(img, "RGBA")
    n = round(total / 3)
    showing = math.ceil(left / 3)
    colour = s["red"] if red else s["petal"]
    for i in range(n):
        deg = wreath_from_her(i, n)
        x, y = polar(GARLAND_R, deg)
        if i < showing:
            petal(d, girl, x, y, deg + 90, 20, colour, s["petal_in"])
        else:
            d.ellipse((x - 2, y - 2, x + 2, y + 2), fill=hexrgb(s["track"]))
    if fall is not None and 0 <= fall < 1 and showing < n:
        deg = wreath_from_her(showing, n)
        x, y = polar(GARLAND_R + 50 * fall, deg)            # outward and down, never across the time
        petal(d, girl, x + 8 * math.sin(fall * 6), y + 50 * fall, deg + 90 + 140 * fall, 20, colour, s["petal_in"],
              round(255 * (1 - fall)))


def clasp(img, frame, girl, name=None):
    """Her face at the top of the round: the wreath's clasp, and the crown over a result. name: the timer's name, her
    name tag under her face, the menu's way in: in her skin the menu is where she is (a tap on her or on it)."""
    img.alpha_composite(disc(frame, CLOSE[girl], 84), (R - 42, 18))
    if name:
        s = SKIN[girl]
        d = ImageDraw.Draw(img, "RGBA")
        w = d.textlength(name, font=font(32)) + 30
        d.rounded_rectangle((R - w / 2 - 20, 104, R + w / 2 + 20, 152), radius=24, fill=hexrgb(s["grey"], 235))
        d.text((R - w / 2, 104 + 4), name, font=font(32), fill=hexrgb(s["ink"]))
        cx, cy = R + w / 2 - 10, 104 + 27
        d.line([(cx - 8, cy - 5), (cx, cy + 3), (cx + 8, cy - 5)], fill=hexrgb(s["ink"]), width=4, joint="curve")


CAPTION_Y = 344                     # under her name tag, the caption goes to the foot


def ripple(img, girl, at, colour, strong):
    """A sound reaching the timer: a ring from the rim inward (far, grey and faint) or from her outward (the beep)."""
    d = ImageDraw.Draw(img, "RGBA")
    if at < 0 or at > 1:
        return
    r = 230 - 140 * at if not strong else 60 + 180 * at
    a = round((150 if strong else 90) * (1 - at))
    d.ellipse((R - r, R - r, R + r, R + r), outline=hexrgb(colour, a), width=6 if strong else 3)


# ---- the screens -----------------------------------------------------------------------------------------------------

def frames_of(args, girl, script, seconds):
    return her_frames(args, girl, script, seconds)


def s_hello(args, girl):
    fr = frames_of(args, girl, [[0, "express", "sleepy"], [1.4, "express", "happy"]], 4.5)
    out = []
    for i, f in enumerate(fr):
        t = i / FPS
        img = screen(girl)
        img.alpha_composite(full(f, girl))
        if t > 1.6:
            bubble(img, girl, "Timer-7654321", 350, 32)
        fade = max(0, 1 - t / 0.8)
        if fade:
            img.alpha_composite(Image.new("RGBA", (D, D), hexrgb(SKIN[girl]["bg"], round(255 * fade))))
        out.append(img)
    return out


def s_ready(args, girl):
    fr = frames_of(args, girl, [[0, "express", "neutral"]], 8)
    out = []
    for f in fr:
        img = screen(girl)
        img.alpha_composite(full(f, girl))
        battery(img, girl)
        bubble(img, girl, "Ready", 262, 48, tail=-40)
        pill(img, girl, "IPSC")
        out.append(img)
    return out


def s_standby(args, girl):
    beep = 3.4
    fr = frames_of(args, girl, [[0, "express", "neutral"], [0.4, "express", "listen"], [beep, "express", "beep"],
                                [beep + 0.5, "express", "surprised"]], beep + 1.4)
    out = []
    s = SKIN[girl]
    for i, f in enumerate(fr):
        t = i / FPS
        img = screen(girl)
        img.alpha_composite(full(f, girl))
        if t < beep:        # the edges close in while the wait runs: the random wait, never its length
            k = min(1, max(0, (t - 0.4) / 3.0))
            v = Image.new("L", (D, D), 0)
            ImageDraw.Draw(v).ellipse((R - 260 + 120 * k, R - 260 + 120 * k, R + 260 - 120 * k, R + 260 - 120 * k),
                                      fill=255)
            v = v.filter(ImageFilter.GaussianBlur(40))
            dark = Image.new("RGBA", (D, D), hexrgb(s["bg"]))
            img = Image.composite(img, dark, v)
            bubble(img, girl, "Standby", 352, 40)
        else:
            ripple(img, girl, (t - beep) / 0.9, s["line"], True)
            bubble(img, girl, "Beep!", 352, 40)
        out.append(img)
    return out


def s_string(args, girl, dim=0.5):
    """She is the screen and the string is drawn over her. dim: how far her face is darkened behind the figures; tried
    at 0 first (the owner, 2026-12-21), where white figures on her pale skin could not be read; at a half they read
    and she stays alive behind them."""
    shots = IPSC[:12]
    seconds = shots[-1] + 1.6
    script = [[0, "express", "focus"]]
    for t in shots:                         # her eyes go to each shot's side of the dial as it lands
        x, _ = polar(DIAL_R, t / TURN_S * 360)
        script.append([t, "look", "right" if x > R + 20 else "left" if x < R - 20 else "up", 600])
    fr = frames_of(args, girl, script, seconds)
    s = SKIN[girl]
    out = []
    for i, f in enumerate(fr):
        t = i / FPS
        img = screen(girl)
        img.alpha_composite(full(f, girl))           # she is the screen; the string is drawn over her
        if dim:
            img.alpha_composite(Image.new("RGBA", (D, D), hexrgb(s["bg"], round(255 * dim))))
        heard = [x for x in shots if x <= t]
        d = ImageDraw.Draw(img, "RGBA")
        dial(img, girl, shots, t, pulse=(t - heard[-1]) if heard else None, track=hexrgb(s["ink"], 60))
        text(d, 124, "Listening ···", 24, hexrgb(s["cap"]))
        if heard:
            number(d, f"{heard[-1]:.2f}", hexrgb(s["ink"]))
            sp = heard[-1] - heard[-2] if len(heard) > 1 else heard[-1]
            text(d, 298, f"{len(heard)} shots · split {sp:.2f}", 32, hexrgb(s["ink"]))
        else:
            number(d, "0.00", hexrgb(s["cap"]))
        out.append(img)
    return out


def s_result(args, girl):
    fr = frames_of(args, girl, [[0.3, "express", "happy"]], 5)
    s = SKIN[girl]
    out = []
    for f in fr:
        img = screen(girl)
        dial(img, girl, IPSC, 99)
        clasp(img, f, girl, "IPSC")
        d = ImageDraw.Draw(img, "RGBA")
        text(d, CAPTION_Y, "String 3 · 82%", 24, hexrgb(s["cap"]))
        number(d, f"{IPSC[-1]:.2f}", hexrgb(s["ink"]))
        text(d, 298, f"{len(IPSC)} shots · first {IPSC[0]:.2f}", 32, hexrgb(s["ink"]))
        out.append(img)
    return out


def s_stage(args, girl):
    # 12 s of a 90 s stage, from 0:21 left: the last 10 s turn the petals her red
    start, seconds = 21.0, 12.0
    fr = frames_of(args, girl, [[0, "express", "focus"], [start - 10 - 0.0, "express", "surprised"]], seconds)
    s = SKIN[girl]
    out = []
    for i in range(len(fr)):
        t = i / FPS
        left = start - t
        img = screen(girl)
        boundary = math.ceil(left / 3) * 3
        fall = (boundary - left) / 1.2 if boundary - left < 1.2 and boundary < start else None
        petal_ring(img, girl, left, 90, red=left <= 10, fall=fall)
        clasp(img, fr[i], girl)
        d = ImageDraw.Draw(img, "RGBA")
        text(d, 124, "time left", 24, hexrgb(s["cap"]))
        if left <= 10:
            d.rounded_rectangle((R - 150, 168, R + 150, 296), radius=26, fill=hexrgb(TAG_BG))   # look here, as Standard
        number(d, f"0:{math.ceil(left):02d}", hexrgb(s["ink"]))
        hits = 4 + (t > 5.5)
        text(d, 298, f"{6 + (t > 5.2)} shots · {hits} hits", 32, hexrgb(s["ink"]))
        out.append(img)
    return out


def s_time(args, girl, clean):
    fr = frames_of(args, girl, [[1.6, "express", "laugh" if clean else "smile"]], 5)
    s = SKIN[girl]
    calls = [True] * 8 if clean else [True, False, True, True, True, True, False, True, True, False]
    out = []
    for i, f in enumerate(fr):
        t = i / FPS
        img = screen(girl)
        d = ImageDraw.Draw(img, "RGBA")
        n = len(calls)
        for k, hit in enumerate(calls):          # the garland again, as the score: a hit in bloom, a miss a grey bud
            deg = wreath_at(k, n)
            x, y = polar(GARLAND_R, deg)
            grow = min(1, max(0, (t - 0.15 * k) / 0.4))
            if hit:
                petal(d, girl, x, y, deg + 90, round(8 + 22 * grow), s["petal"], s["petal_in"])
            else:
                d.ellipse((x - 5, y - 5, x + 5, y + 5), fill=hexrgb(s["grey"]))
        if clean and 1.6 < t < 4.2:              # a clean stage: her petals burst from the garland
            k = (t - 1.6) / 2.6
            for j in range(16):
                a = wreath_at(j, 16)
                x, y = polar(GARLAND_R + 90 * k, a)
                petal(d, girl, x, y + 70 * k * k, a + 240 * k, 20, s["petal"], s["petal_in"], round(255 * (1 - k)))
        clasp(img, f, girl, "PRS")
        d = ImageDraw.Draw(img, "RGBA")
        text(d, CAPTION_Y, "Time · 82%", 24, hexrgb(s["cap"]))
        number(d, str(sum(calls)), hexrgb(s["ink"]))
        text(d, 298, f"hits of {n} · last 1:{21.4 if clean else 28.6}", 32, hexrgb(s["ink"]))
        out.append(img)
    return out


def s_armed(args, girl):
    far, beep, seconds = 2.6, 6.6, 8.2
    fr = frames_of(args, girl, [[0, "express", "listen"], [far + 0.35, "express", "peek_one"],
                                [far + 1.3, "express", "listen"], [beep + 0.25, "express", "beep"],
                                [beep + 0.8, "express", "surprised"]], seconds)
    s = SKIN[girl]
    out = []
    for i, f in enumerate(fr):
        t = i / FPS
        img = screen(girl)
        img.alpha_composite(full(f, girl))
        ripple(img, girl, (t - far) / 1.0, s["cap"], False)
        ripple(img, girl, (t - beep) / 0.9, s["line"], True)
        battery(img, girl)
        passed = 1 + (t > far + 0.4)
        if t > beep + 0.2:
            bubble(img, girl, "Beep!", 262, 40)
        else:
            bubble(img, girl, "Listening ··· 1:30", 258, 32)
            bubble(img, girl, f"far beeps passed by: {passed}", 310, 24)
        pill(img, girl, "Companion")
        out.append(img)
    return out


def s_kept(args, girl):
    fr = frames_of(args, girl, [[0.2, "express", "dizzy"]], 4.5)
    s = SKIN[girl]
    out = []
    for f in fr:
        img = screen(girl)
        clasp(img, f, girl, "IPSC")
        d = ImageDraw.Draw(img, "RGBA")
        text(d, CAPTION_Y, "String 3, kept · 82%", 24, hexrgb(s["cap"]))
        number(d, "8.41", hexrgb(s["ink"]))
        text(d, 298, "12 shots, then a restart", 32, hexrgb(s["ink"]))
        out.append(img)
    return out


def s_off(args, girl):
    fr = frames_of(args, girl, [[0, "express", "smile"], [0.8, "express", "sleepy"], [2.4, "express", "listen"]], 4.6)
    s = SKIN[girl]
    out = []
    for i, f in enumerate(fr):
        t = i / FPS
        img = screen(girl)
        img.alpha_composite(full(f, girl))
        bubble(img, girl, "Going off", 352, 40)
        fade = min(1, max(0, (t - 2.8) / 1.6))       # the screen fades out as XiaomanHID's does (its ADR-014)
        if fade:
            img.alpha_composite(Image.new("RGBA", (D, D), hexrgb(s["bg"], round(255 * fade))))
        out.append(img)
    return out


SCREENS = {"hello": s_hello, "ready": s_ready, "standby": s_standby, "string": s_string,
"result": s_result,
           "stage": s_stage, "time_clean": lambda a, g: s_time(a, g, True), "time": lambda a, g: s_time(a, g, False),
           "armed": s_armed, "kept": s_kept, "off": s_off}
POSTER = {"standby": 0.45, "string": 0.6, "stage": 0.35, "time_clean": 0.5, "time": 0.9, "armed": 0.15, "hello": 0.6,
          "off": 0.15}           # which moment a still board shows, as a share of the screen's time


def save(frames, girl, name):
    OUT.mkdir(parents=True, exist_ok=True)
    frames = [round_off(f) for f in frames]
    frames[0].save(OUT / f"{girl}_{name}.webp", save_all=True, append_images=frames[1:], duration=1000 // FPS,
                   loop=0, quality=62, method=3)
    frames[min(len(frames) - 1, int(len(frames) * POSTER.get(name, 0.9)))].save(OUT / f"{girl}_{name}.png")
    if name == "stage":
        frames[-1].save(OUT / f"{girl}_stage_last.png")
    return (OUT / f"{girl}_{name}.webp").stat().st_size


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--xiaoman", type=pathlib.Path, default=pathlib.Path(r"C:\workspace\XiaomanHID"))
    ap.add_argument("--girl", choices=["claude", "deepseek"], action="append")
    ap.add_argument("--only", action="append")
    args = ap.parse_args()
    for girl in args.girl or ["claude", "deepseek"]:
        for name, make in SCREENS.items():
            if args.only and name not in args.only:
                continue
            size = save(make(args, girl), girl, name)
            print(f"{girl}_{name}.webp {size // 1024} KB")


if __name__ == "__main__":
    sys.exit(main())
