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
PLEX = REPO / "components" / "plex_fonts" / "plex" / "IBMPlexSansCondensed-Medium.ttf"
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
DIAL_R = 180                        # inside the buttons' words, outside the figures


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


GARLAND_R, CLASP, OPEN = 176, 30, 50   # her wreath: on the time ring's radius, over the top from 230 degrees round
                                        # to 130, parted at 12 o'clock for the name tag, open at the foot


def wreath_at(k, n):
    """The k-th of n places on the wreath, read from its lower left end, over the top, to its lower right end."""
    side = (180 - OPEN) - CLASP                     # each side of the clasp, in degrees
    u = (k + 0.5) / n * 2 * side
    return (180 + OPEN + u) % 360 if u < side else CLASP + (u - side)


def wreath_from_her(i, n):
    """The i-th place counted from 12 o'clock outward, right and left by turns: the time left goes from the ends."""
    side = (180 - OPEN) - CLASP
    j, right = divmod(i, 2)
    off = (j + 0.5) / (n / 2) * side
    return CLASP + off if right == 0 else 360 - CLASP - off


def petal_ring(img, girl, left, total, red=False, fall=None):
    """The time left as her wreath: a petal for every 3 s lying along it, the wreath closing in toward 12 o'clock from
    both ends as the time runs; the petal whose 3 s ran out drifts down."""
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


def name_tag(img, girl, name):
    """The timer's name, the menu's way in: in her skin a tag at the top of the round on every screen that has a
    menu, over her hair and under the battery, clear of her eyes, so the dial and the wreath keep the whole rim."""
    s = SKIN[girl]
    d = ImageDraw.Draw(img, "RGBA")
    w = d.textlength(name, font=font(32)) + 30
    d.rounded_rectangle((R - w / 2 - 20, TAG_Y, R + w / 2 + 20, TAG_Y + 48), radius=24, fill=hexrgb(s["grey"], 235))
    d.text((R - w / 2, TAG_Y + 4), name, font=font(32), fill=hexrgb(s["ink"]))
    cx, cy = R + w / 2 - 10, TAG_Y + 27
    d.line([(cx - 8, cy - 5), (cx, cy + 3), (cx + 8, cy - 5)], fill=hexrgb(s["ink"]), width=4, joint="curve")


TAG_Y = 62                          # the name tag's top: under the battery (22 to 56), above her eyes
CAPTION_Y = 344                     # with the name tag at the top, a result's caption goes to the foot
DIM = 0.5                           # her face behind figures that are read: at half they read and she stays alive


def backdrop(img, frame, girl, dim=0.0):
    """She is the screen: her whole moving face, darkened by dim where figures are read over her."""
    img.alpha_composite(full(frame, girl))
    if dim:
        img.alpha_composite(Image.new("RGBA", (D, D), hexrgb(SKIN[girl]["bg"], round(255 * dim))))


def foot_tag(img, girl, words, tag_words):
    """The caption at the foot with a look-here tag beside it (the battery when low)."""
    s = SKIN[girl]
    d = ImageDraw.Draw(img, "RGBA")
    f24, f32 = font(24), font(32)
    w1, w2 = d.textlength(words, font=f24), d.textlength(tag_words, font=f32) + 24
    x = R - (w1 + 14 + w2) / 2
    d.text((x, CAPTION_Y + 4), words, font=f24, fill=hexrgb(s["cap"]))
    d.rounded_rectangle((x + w1 + 14, CAPTION_Y - 4, x + w1 + 14 + w2, CAPTION_Y + 36), radius=10, fill=hexrgb(TAG_BG))
    d.text((x + w1 + 26, CAPTION_Y - 2), tag_words, font=f32, fill=(255, 255, 255, 255))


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


def still(args, girl, script, seconds, draw):
    """A screen where she moves and the timer's parts stand: draw(img, d, t) puts them over her."""
    out = []
    for i, f in enumerate(frames_of(args, girl, script, seconds)):
        img = screen(girl)
        draw(img, f, i / FPS)
        out.append(img)
    return out


def s_hello(args, girl):
    def draw(img, f, t):
        backdrop(img, f, girl)
        if t > 1.6:
            bubble(img, girl, "Timer-7654321", 350, 32)
        fade = max(0, 1 - t / 0.8)
        if fade:
            img.alpha_composite(Image.new("RGBA", (D, D), hexrgb(SKIN[girl]["bg"], round(255 * fade))))
    return still(args, girl, [[0, "express", "sleepy"], [1.4, "express", "happy"]], 4.5, draw)


def s_idle(args, girl):
    def draw(img, f, t):
        backdrop(img, f, girl)
        battery(img, girl)
        name_tag(img, girl, "IPSC")
        bubble(img, girl, "Ready, then Start", 340, 32, tail=-40)
    return still(args, girl, [[0, "express", "neutral"]], 8, draw)


def s_ready(args, girl):
    """Made ready, by the first press of Blue: the officer's call to Start."""
    def draw(img, f, t):
        backdrop(img, f, girl)
        battery(img, girl)
        bubble(img, girl, "Ready", 292, 48, tail=-40)
        bubble(img, girl, "the beep 1 to 4 s after Start", 370, 24)
    return still(args, girl, [[0, "express", "neutral"]], 8, draw)


def s_standby(args, girl):
    beep = 3.4
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl)
        if t < beep:        # the edges close in while the wait runs: at one pace, never telling the wait's length
            k = min(1, max(0, (t - 0.4) / 3.0))
            v = Image.new("L", (D, D), 0)
            ImageDraw.Draw(v).ellipse((R - 260 + 120 * k, R - 260 + 120 * k, R + 260 - 120 * k, R + 260 - 120 * k),
                                      fill=255)
            v = v.filter(ImageFilter.GaussianBlur(40))
            img.paste(Image.composite(img, Image.new("RGBA", (D, D), hexrgb(s["bg"])), v))
            bubble(img, girl, "Standby", 352, 40)
        else:
            ripple(img, girl, (t - beep) / 0.9, s["line"], True)
            bubble(img, girl, "Beep!", 352, 40)
    return still(args, girl, [[0, "express", "neutral"], [0.4, "express", "listen"], [beep, "express", "beep"],
                              [beep + 0.5, "express", "surprised"]], beep + 1.4, draw)


def s_string(args, girl):
    """She is the screen and the string is drawn over her, her face at half (tried without first, the owner
    2026-12-21: white figures on her pale skin could not be read)."""
    shots = IPSC[:12]
    script = [[0, "express", "focus"]]
    for t in shots:                         # her eyes go to each shot's side of the dial as it lands
        x, _ = polar(DIAL_R, t / TURN_S * 360)
        script.append([t, "look", "right" if x > R + 20 else "left" if x < R - 20 else "up", 600])
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl, DIM)
        heard = [x for x in shots if x <= t]
        dial(img, girl, shots, t, pulse=(t - heard[-1]) if heard else None, track=hexrgb(s["ink"], 60))
        d = ImageDraw.Draw(img, "RGBA")
        text(d, 124, "Listening ···", 24, hexrgb(s["cap"]))
        if heard:
            number(d, f"{heard[-1]:.2f}", hexrgb(s["ink"]))
            sp = heard[-1] - heard[-2] if len(heard) > 1 else heard[-1]
            text(d, 298, f"{len(heard)} shots · split {sp:.2f}", 32, hexrgb(s["ink"]))
        else:
            number(d, "0.00", hexrgb(s["cap"]))
    return still(args, girl, script, shots[-1] + 1.6, draw)


def s_result(args, girl):
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl, DIM)
        dial(img, girl, IPSC, 99, track=hexrgb(s["ink"], 60))
        name_tag(img, girl, "IPSC")
        d = ImageDraw.Draw(img, "RGBA")
        number(d, f"{IPSC[-1]:.2f}", hexrgb(s["ink"]))
        text(d, 298, f"{len(IPSC)} shots · first {IPSC[0]:.2f}", 32, hexrgb(s["ink"]))
        text(d, CAPTION_Y, "String 3 · 82%", 24, hexrgb(s["cap"]))
    return still(args, girl, [[0.3, "express", "happy"]], 5, draw)


def s_stage(args, girl, caption="time left", hits=True):
    # 12 s of a 90 s stage, from 0:21 left: the last 10 s turn the petals her red
    start, seconds = 21.0, 12.0
    s = SKIN[girl]

    def draw(img, f, t):
        left = start - t
        backdrop(img, f, girl, DIM)
        boundary = math.ceil(left / 3) * 3
        fall = (boundary - left) / 1.2 if boundary - left < 1.2 and boundary < start else None
        petal_ring(img, girl, left, 90, red=left <= 10, fall=fall)
        d = ImageDraw.Draw(img, "RGBA")
        text(d, 124, caption, 24, hexrgb(s["cap"]))
        if left <= 10:
            d.rounded_rectangle((R - 150, 168, R + 150, 296), radius=26, fill=hexrgb(TAG_BG))   # look here, as Standard
        number(d, f"0:{math.ceil(left):02d}", hexrgb(s["ink"]))
        shots = 6 + (t > 5.2)
        text(d, 298, f"{shots} shots · {4 + (t > 5.5)} hits" if hits else f"{shots} shots", 32, hexrgb(s["ink"]))
    return still(args, girl, [[0, "express", "focus"], [start - 10, "express", "surprised"]], seconds, draw)


def s_time(args, girl, clean):
    s = SKIN[girl]
    calls = [True] * 8 if clean else [True, False, True, True, True, True, False, True, True, False]
    n = len(calls)

    def draw(img, f, t):
        backdrop(img, f, girl, DIM)
        d = ImageDraw.Draw(img, "RGBA")
        for k, hit in enumerate(calls):          # the wreath again, as the score: a hit in bloom, a miss a grey bud
            deg = wreath_at(k, n)
            x, y = polar(GARLAND_R, deg)
            grow = min(1, max(0, (t - 0.15 * k) / 0.4))
            if hit:
                petal(d, girl, x, y, deg + 90, round(8 + 22 * grow), s["petal"], s["petal_in"])
            else:
                d.ellipse((x - 5, y - 5, x + 5, y + 5), fill=hexrgb(s["cap"]))
        if clean and 1.6 < t < 4.2:              # a clean stage: her petals burst from the wreath
            k = (t - 1.6) / 2.6
            for j in range(16):
                a = wreath_at(j, 16)
                x, y = polar(GARLAND_R + 90 * k, a)
                petal(d, girl, x, y + 70 * k * k, a + 240 * k, 20, s["petal"], s["petal_in"], round(255 * (1 - k)))
        name_tag(img, girl, "PRS")
        number(d, str(sum(calls)), hexrgb(s["ink"]))
        text(d, 298, f"hits of {n} · last 1:{21.4 if clean else 28.6}", 32, hexrgb(s["ink"]))
        text(d, CAPTION_Y, "Time · 82%", 24, hexrgb(s["cap"]))
    return still(args, girl, [[1.6, "express", "laugh" if clean else "smile"]], 5, draw)


def s_armed(args, girl):
    far, beep = 2.6, 6.6
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl)
        ripple(img, girl, (t - far) / 1.0, s["cap"], False)
        ripple(img, girl, (t - beep) / 0.9, s["line"], True)
        battery(img, girl)
        name_tag(img, girl, "Companion")
        if t > beep + 0.2:
            bubble(img, girl, "Beep!", 300, 40)
        else:
            bubble(img, girl, "Listening ··· 1:30", 300, 32)
            bubble(img, girl, f"far beeps passed by: {1 + (t > far + 0.4)}", 358, 24)
    return still(args, girl, [[0, "express", "listen"], [far + 0.35, "express", "peek_one"],
                              [far + 1.3, "express", "listen"], [beep + 0.25, "express", "beep"],
                              [beep + 0.8, "express", "surprised"]], 8.2, draw)


def number_screen(args, girl, expression, name, figures, line, caption, line_size=32, tag_words=None, seconds=4.5,
                  script=None):
    """A number to read over her: her face at half, her name tag, the figures, a line, the caption at the foot."""
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl, DIM)
        name_tag(img, girl, name)
        d = ImageDraw.Draw(img, "RGBA")
        number(d, figures, hexrgb(s["ink"]))
        text(d, 298, line, line_size, hexrgb(s["ink"] if line_size >= 32 else s["cap"]))
        if tag_words:
            foot_tag(img, girl, caption, tag_words)
        else:
            text(d, CAPTION_Y, caption, 24, hexrgb(s["cap"]))
    return still(args, girl, script or [[0.2, "express", expression]], seconds, draw)


def s_kept(args, girl):
    return number_screen(args, girl, "dizzy", "IPSC", "8.41", "12 shots, then a restart", "String 3, kept · 82%")


def s_prs_ready(args, girl):
    return number_screen(args, girl, "smile", "PRS", "1:30", "warns at 30 s and 10 s left", "Stage time · 82%", 24)


def s_prs_made_ready(args, girl):
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl, DIM)
        d = ImageDraw.Draw(img, "RGBA")
        number(d, "1:30", hexrgb(s["ink"]))
        text(d, 298, "the beep 1 to 3 s after Start", 24, hexrgb(s["cap"]))
        text(d, CAPTION_Y, "Ready · 82%", 24, hexrgb(s["cap"]))
    return still(args, girl, [[0.2, "express", "smile"]], 4.5, draw)


def s_companion_idle(args, girl):
    return number_screen(args, girl, "smile", "Companion", "1:30", "linked: HUD-1234567", "The rifle's stage time · 82%",
                         24)


def s_companion_time(args, girl):
    return number_screen(args, girl, "happy", "Companion", "1.4", "10 shots · the last 1:28.6",
                         "Time · seconds to spare · 82%", script=[[0.3, "express", "happy"]])


def s_low_battery(args, girl):
    return number_screen(args, girl, "sleepy", "IPSC", f"{IPSC[-1]:.2f}", f"{len(IPSC)} shots · first {IPSC[0]:.2f}",
                         "String 3", tag_words="9%")


def s_none_heard(args, girl):
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl, DIM)
        name_tag(img, girl, "IPSC")
        d = ImageDraw.Draw(img, "RGBA")
        w = d.textlength("No shots heard", font=font(32)) + 24
        d.rounded_rectangle((R - w / 2, R - 34, R + w / 2, R + 6), radius=10, fill=hexrgb(TAG_BG))
        text(d, R - 32, "No shots heard", 32, (255, 255, 255, 255))
        text(d, CAPTION_Y, "String 4", 24, hexrgb(s["cap"]))
    return still(args, girl, [[0.2, "express", "thinking"]], 4.5, draw)


def s_linking(args, girl):
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl, DIM)
        d = ImageDraw.Draw(img, "RGBA")
        text(d, 64, "Linking", 24, hexrgb(s["cap"]))
        text(d, 120, "this timer", 24, hexrgb(s["cap"]))
        text(d, 150, "Timer-7654321", 32, hexrgb(s["ink"]))
        text(d, 222, "Asking HUD-2345678 ···", 32, hexrgb(s["ink"]))
        text(d, 270, "answer on the unit", 24, hexrgb(s["cap"]))
    return still(args, girl, [[0.2, "express", "shy"]], 4.5, draw)


def s_backdrop(args, girl):
    """Her face at half behind the pages that are only read or tapped (menus, settings, review): one still frame."""
    return still(args, girl, [[0, "express", "smile"]], 0.6, lambda img, f, t: backdrop(img, f, girl, DIM))


def s_off(args, girl):
    s = SKIN[girl]

    def draw(img, f, t):
        backdrop(img, f, girl)
        bubble(img, girl, "Going off", 352, 40)
        fade = min(1, max(0, (t - 2.8) / 1.6))       # the screen fades out as XiaomanHID's does (its ADR-014)
        if fade:
            img.alpha_composite(Image.new("RGBA", (D, D), hexrgb(s["bg"], round(255 * fade))))
    return still(args, girl, [[0, "express", "smile"], [0.8, "express", "sleepy"], [2.4, "express", "listen"]], 4.6,
                 draw)


SCREENS = {"hello": s_hello, "idle": s_idle, "ready": s_ready, "prs_made_ready": s_prs_made_ready, "standby": s_standby, "string": s_string, "result": s_result,
           "stage": s_stage, "time_clean": lambda a, g: s_time(a, g, True), "time": lambda a, g: s_time(a, g, False),
           "armed": s_armed, "kept": s_kept, "off": s_off, "prs_ready": s_prs_ready,
           "companion_idle": s_companion_idle, "companion_time": s_companion_time, "low_battery": s_low_battery,
           "none_heard": s_none_heard, "linking": s_linking, "backdrop": s_backdrop,
           "companion_run": lambda a, g: s_stage(a, g, "the beep heard", hits=False)}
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
    if name == "backdrop":                       # behind many pages on a board: small, as a JPEG
        frames[-1].convert("RGB").save(OUT / f"{girl}_backdrop.jpg", quality=82)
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
