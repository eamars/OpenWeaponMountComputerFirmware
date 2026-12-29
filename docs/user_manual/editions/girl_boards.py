"""The boards in the girls' skins (ADR-026, ADR-028): the manual's boards drawn in a girl's skin, one theme per girl
(each board her theme has a speech bubble for), as the unit wears it.

- claude: Claude娘, "ors scholar": very long orange hair, an orange flower and a black bow, a white scholar dress with
  a black corset, a white capelet and a gold chain. Her colours: orange, ivory, corset black, gold.
- deepseek: DeepSeek's whale girl (大肥鱼): very long gradient-blue hair, whale-fin ears, blue bows, a whale tail,
  a navy maid dress with a white frilled apron. Her colours: DeepSeek blue, navy, sea-glass mint, white lace.

The real boards are drawn by ../tools; this script takes their HTML and re-skins it: every colour mapped to the girl's,
the buttons glossed, rounded fonts, a themed page, and the girl herself (stickers cut from art/, made by make_girls.py
on the local image service). Nothing in ../tools changes. The four button meanings keep four distinct colours.
On the level (boards 02 to 04) the levelled screen shows her flat redraw (art/<girl>_flat.png, her key visual redrawn flat
by the image service's edit model) on her field colour, and each lean turns the screen one of her colours.

    venv/Scripts/python docs/user_manual/editions/girl_boards.py claude|deepseek [--resolver] [--canvas DIR]
    venv/Scripts/python docs/user_manual/editions/girl_boards.py claude|deepseek --station|--timer [--only 35.2]

Writes docs/user_manual/build/<girl>_<board>.png for each board (and its HTML); with --canvas, also the design
canvas's <Girl><Name>.dc.html (build.CANVAS_NAMES) into DIR, for its "Editions" page. With --resolver, the
resolver's boards (ADR-027's folder) instead."""
import argparse
import base64
import io
import json
import pathlib
import re
import sys
import urllib.parse

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = pathlib.Path(__file__).parent
sys.path.insert(0, str(HERE.parent / "tools"))
import boards     # noqa: E402
import build      # noqa: E402
import guide00    # noqa: E402
import layout     # noqa: E402
import screens    # noqa: E402

OUT = HERE.parent / "build"
ART = HERE / "art"
# How much of each picture a sticker keeps, from the top (the rest, the default): the gesture must be in it
KEEP = {"claude_focus.png": 0.8, "claude_worried.png": 0.8, "claude_cheer.png": 0.8, "claude_teach.png": 0.9,
        "deepseek_focus.png": 0.8, "deepseek_worried.png": 0.9, "deepseek_cheer.png": 0.8, "deepseek_teach.png": 1.0}
HEX = re.compile(r"#(?:[0-9a-fA-F]{6}|[0-9a-fA-F]{3})(?![0-9a-fA-F])")

# The boards' own colours, by what they are; each theme maps them
ON_UNIT = ["#000000", "#000", "#ffffff", "#fff", "#ff9800", "#212121", "#bdbdbd", "#757575", "#ff5252", "#ef5350",
           "#ffc107", "#ffcc80", "#ffb74d", "#ffe0b2", "#2c2c30", "#4a4a4e", "#6d6d72"]
BUTTONS = ["#f57c00", "#0288d1", "#c62828", "#424242"]     # action, confirm, danger, neutral
MEANINGS = ["action", "confirm", "danger", "neutral"]
LEFT, RIGHT, LEVEL = "#03a9f4", "#ffc107", "#8bc34a"      # the level's default colours, as screens.py draws them
TIMER_RED = screens.TIMER_COLOURS["last"]                   # the timer's last 10 s: her red
LEVEL_RECTS = {(w, h): f'<rect width="{w}" height="{h}" fill="#8bc34a"></rect>'   # a levelled screen's whole fill
               for w, h in ((280, 456), (456, 280))}
PRESSED = "#212121"

# ---- the themes ------------------------------------------------------------------------------------------------------

PETAL = "M0 -12 C7 -12 10 -3 6 4 C4 8 0 11 0 11 C0 11 -4 8 -6 4 C-10 -3 -7 -12 0 -12 Z"


def sparkle(x, y, size, colour):
    s = size / 2
    return (f'<svg class="deco" style="left:{x}px;top:{y}px" width="{size}" height="{size}" viewBox="-{s} -{s} {size} {size}">'
            f'<path d="M0 -{s} Q{s*.18} -{s*.18} {s} 0 Q{s*.18} {s*.18} 0 {s} Q-{s*.18} {s*.18} -{s} 0 '
            f'Q-{s*.18} -{s*.18} 0 -{s} Z" fill="{colour}"></path></svg>')


def blossom(x, y, size, opacity, rot):
    petals = "".join(f'<path d="{PETAL}" transform="rotate({i * 72}) translate(0 -11)" fill="#ffb06a" '
                     f'stroke="#e8702a" stroke-width="1.2"></path>' for i in range(5))
    return (f'<svg class="deco" style="left:{x}px;top:{y}px;opacity:{opacity}" width="{size}" height="{size}" '
            f'viewBox="-32 -32 64 64"><g transform="rotate({rot})">{petals}<circle r="5" fill="#d8a947"></circle>'
            f'</g></svg>')


def petal(x, y, size, rot):
    return (f'<svg class="deco" style="left:{x}px;top:{y}px;opacity:.75" width="{size}" height="{size}" '
            f'viewBox="-14 -14 28 28"><path d="{PETAL}" transform="rotate({rot})" fill="#ffb06a" stroke="#e8702a" '
            f'stroke-width="1.2"></path></svg>')


def gold_chain(y):
    links = "".join(f'<ellipse cx="{x}" cy="6" rx="7" ry="4" fill="none" stroke="#d8a947" stroke-width="2"></ellipse>'
                    for x in range(8, 1260, 13))
    return f'<svg class="deco" style="left:42px;top:{y}px;opacity:.7" width="1270" height="12">{links}</svg>'


def claude_deco(height):
    d = [blossom(1260, 330, 64, .55, 10), blossom(1290, 980, 50, .45, 30), blossom(-14, height - 120, 80, .5, 5),
         blossom(640, height - 70, 46, .4, 50), blossom(1180, height - 140, 64, .5, 20)]
    d += [petal(1220, 450, 22, 40), petal(1300, 660, 18, 120), petal(1240, 1200, 20, 200), petal(30, 720, 18, 300),
          petal(900, height - 40, 18, 160)]
    d += [sparkle(520, 40, 26, "#d8a947"), sparkle(570, 92, 14, "#f08a3c"), sparkle(1320, 250, 18, "#d8a947"),
          sparkle(20, 1000, 20, "#f08a3c"), sparkle(1320, 1400, 22, "#d8a947")]
    return "".join(d) + gold_chain(232)


def bubble(x, y, r, opacity=.6):
    return (f'<svg class="deco" style="left:{x}px;top:{y}px;opacity:{opacity}" width="{2 * r + 4}" height="{2 * r + 4}">'
            f'<circle cx="{r + 2}" cy="{r + 2}" r="{r}" fill="rgba(143,211,255,.18)" stroke="#8fb8ff" stroke-width="2">'
            f'</circle><path d="M{r * .55 + 2} {r * .7 + 2} Q{r * .7 + 2} {r * .45 + 2} {r + 2} {r * .45 + 2}" '
            f'fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round"></path></svg>')


def whale(x, y, w, flip=False, opacity=.55):
    """A small whale, as on her hair clip."""
    t = "translate(100 0) scale(-1 1)" if flip else ""   # mirrored across its own 100-wide drawing
    return (f'<svg class="deco" style="left:{x}px;top:{y}px;opacity:{opacity}" width="{w}" height="{w * .6:.0f}" '
            f'viewBox="0 0 100 60"><g transform="{t}">'
            f'<path d="M8 34 Q10 12 40 12 Q70 12 80 30 Q86 22 96 16 Q94 30 90 36 Q96 44 98 52 Q86 48 80 42 '
            f'Q66 56 40 54 Q10 54 8 34 Z" fill="#4d6bfe"></path>'
            f'<path d="M14 40 Q40 52 72 40 Q60 52 40 52 Q20 52 14 40 Z" fill="#dfe8ff"></path>'
            f'<circle cx="26" cy="30" r="3.5" fill="#0d1330"></circle>'
            f'<path d="M30 8 Q32 2 36 6 M34 8 Q38 0 42 6" fill="none" stroke="#8fd3ff" stroke-width="3" '
            f'stroke-linecap="round"></path></g></svg>')


def wave_rule(y):
    path = "M0 8 " + " ".join(f"Q{x + 10} {0 if (x // 20) % 2 == 0 else 16} {x + 20} 8" for x in range(0, 1260, 20))
    return (f'<svg class="deco" style="left:42px;top:{y}px;opacity:.7" width="1270" height="16">'
            f'<path d="{path}" fill="none" stroke="#6f8bff" stroke-width="2.5" stroke-linecap="round"></path></svg>')


def deepseek_deco(height):
    d = [bubble(1270, 330, 22), bubble(1300, 300, 12), bubble(1250, 980, 16), bubble(2, 760, 18), bubble(12, 726, 8),
         bubble(640, height - 60, 14), bubble(1300, 1350, 20), bubble(560, 36, 12), bubble(600, 90, 7)]
    d += [whale(224, 116, 110, False, .7), whale(150, 168, 56, True, .45)]   # under the ribbon: no bubble reaches there
    d += [sparkle(520, 48, 22, "#8fd3ff"), sparkle(1320, 250, 18, "#4d6bfe"), sparkle(20, 1000, 18, "#8fd3ff")]
    return "".join(d) + wave_rule(228)


# ---- button trims: small images over the button's fill and under its words, as an LVGL image on a button ---------------

HEART = ("M12 21C12 21 3 14.5 3 8.6C3 5.5 5.4 3.5 8 3.5C9.8 3.5 11.2 4.5 12 5.8C12.8 4.5 14.2 3.5 16 3.5"
         "C18.6 3.5 21 5.5 21 8.6C21 14.5 12 21 12 21Z")


def svg(body, box="0 0 24 24"):
    return f"<svg xmlns='http://www.w3.org/2000/svg' viewBox='{box}'>{body}</svg>"


def heart(fill="#fff", stroke="none", width=0, opacity=.9):
    return svg(f"<path d='{HEART}' fill='{fill}' stroke='{stroke}' stroke-width='{width}' opacity='{opacity}'/>")


def popped_heart(fill):
    lines = "".join(f"<path d='{d}' stroke='#fff' stroke-width='1.6' stroke-linecap='round'/>"
                    for d in ("M3 4L5.5 6.5", "M12 1V4", "M21 4L18.5 6.5"))
    return svg(f"<g transform='translate(3.6 5.4) scale(.7)'><path d='{HEART}' fill='{fill}'/></g>{lines}")


def flower(centre):
    petals = "".join(f"<ellipse cx='12' cy='6.6' rx='3.7' ry='5' fill='#fff' opacity='.92' "
                     f"transform='rotate({i * 72} 12 12)'/>" for i in range(5))
    return svg(f"{petals}<circle cx='12' cy='12' r='2.8' fill='{centre}'/>")


def little_whale(eye):
    return svg("<path d='M8 34Q10 12 40 12Q70 12 80 30Q86 22 96 16Q94 30 90 36Q96 44 98 52Q86 48 80 42Q66 56 40 54"
               f"Q10 54 8 34Z' fill='#fff' opacity='.92'/><circle cx='26' cy='30' r='4' fill='{eye}'/>"
               "<path d='M30 8Q32 2 36 6M34 8Q38 0 42 6' fill='none' stroke='#fff' stroke-width='4' "
               "stroke-linecap='round'/>", "0 0 100 60")


def bubbles():
    return svg("".join(f"<circle cx='{x}' cy='{y}' r='{r}' fill='rgba(255,255,255,.15)' stroke='#fff' "
                       f"stroke-width='1.4'/>" for x, y, r in ((7, 17, 4.6), (16, 10, 3.4), (11, 4, 2.2))))


def lace(hole):
    return svg(f"<path d='M0 9L0 6A5 5 0 0 1 10 6A5 5 0 0 1 20 6L20 9Z' fill='#fff' opacity='.9'/>"
               f"<circle cx='5' cy='6' r='1.1' fill='{hole}'/><circle cx='15' cy='6' r='1.1' fill='{hole}'/>",
               "0 0 20 9")


CORNER = "right 10px top 8px / 24px 24px no-repeat"


def layer(image, where=CORNER):
    """One background layer: the image as a data URI, fully escaped so it sits in a style attribute and no colour
    in it is mapped again."""
    return f"url(data:image/svg+xml,{urllib.parse.quote(image, safe='')}) {where}"


THEMES = {
    "claude": dict(
        title="Claude-chan edition", canvas="Claude", icon="❀",
        art={"00_buttons": "claude_explain_2.png", "0.1_at_a_glance": "claude_wink_0.png",
             "1.1_setting_up": "claude_wink_0.png",
             "2.1_compass": "claude_focus.png", "2.2_compass_start": "claude_focus.png",
             "2.3_compass_moves": "claude_focus.png", "2.4_compass_end": "claude_cheer.png",
             "2.5_on_the_rifle": "claude_focus.png",
             "3.1_level": "claude_explain_2.png", "3.2_foregrounds": "claude_wink_0.png",
             "3.3_kestrel_stream": "claude_explain_2.png", "3.4_dope_card": "claude_wink_0.png",
             "3.5_timer": "claude_explain_2.png",
             "3.6_settings": "claude_wink_0.png",
             "4.1_when_something_goes_wrong": "claude_worried.png",
             "5.1_updating": "claude_cheer.png",
             "6.1_developers": "claude_teach.png",
             "27.1_resolver_tiles": "claude_explain_2.png", "27.2_target_card": "claude_focus.png",
             "27.3_wind": "claude_wink_0.png", "27.4_rifles": "claude_teach.png", "27.5_weather": "claude_cheer.png",
             "32.1_starting_up": "claude_wink_0.png", "32.2_did_not_start": "claude_worried.png",
             "34.1_charging_before_start": "claude_wink_0.png", "34.2_too_flat_to_start": "claude_worried.png"},
        say={"34.1_charging_before_start": "Plugged in nearly flat? I rest in the dark and charge, just my "
                                           "battery showing. From 10% tap me awake; at 30% I get up by myself ♪",
             "34.2_too_flat_to_start": "Under 10% I'm too flat to start: I show you my charge and stay off. Plug me "
                                       "in: from 10% a press wakes me, and at 30% I start by myself.",
             "32.1_starting_up": "Good morning ♪ I come up first and tell you what I'm starting. The ring turns "
                                 "while I work, then I fade into the level.",
             "32.2_did_not_start": "If a part I need won't start, I stop the ring and tell you which in rose, then I "
                                   "start again by myself. Same line every time? Then that part needs a look.",
             "27.1_resolver_tiles": "Swipe right from the level for my target card, then rifles, then the weather "
                                    "♪ Set a rifle and the weather once; each stage is only the card.",
             "27.2_target_card": "One target or a whole stage, the same card! A range, an aim and Set for each, "
                                 "then <b>Send</b> it all to the dope card. <b>Overview</b> shows it from above ♪",
             "27.3_wind": "One wind for the whole card, from a compass bearing. Aim into it and tap Set, and each "
                          "target's row gives it on its own line as a clock ♪",
             "27.4_rifles": "Pick up to six guns from your Kestrel 5700, or send them from Kestrel LiNK. The "
                            "rifle in use wears a white ring ♪",
             "27.5_weather": "The Kestrel keeps my weather fresh, or you type it in by hand. I show the density "
                             "altitude I work with ♪",
             "00_buttons": "One colour, one meaning! <b>Gold</b> does the thing, <b>orange</b> keeps your value, and "
                           "<b>rose</b> means I ask first: it can't be undone, or it could hurt.",
             "0.1_at_a_glance": "The level is home! Swipe to the timer, the dope card or settings, and swipe back the "
                               "other way ♪",
             "1.1_setting_up": "Charge me and give me your Wi-Fi for updates ♪ Using a Kestrel? Pair me with it "
                              "too.",
             "2.1_compass": "Calibrate my compass off the rifle, in about a minute. I only show a bearing I can "
                           "trust.",
             "2.2_compass_start": "Unplug my charger and hold me upright, off the rifle, outdoors. I run this in "
                                 "portrait, whatever my rotation.",
             "2.3_compass_moves": "Three full turns: a steering wheel, a somersault, a revolving door. All the way "
                                 "round each time, and I move on by myself ♪",
             "2.4_compass_end": "A pass is saved at once! A strong field, and you choose; anything else, I say why "
                               "and keep the calibration I had ♪",
             "2.5_on_the_rifle": "Turn my screen to read upright from behind the rifle, then level the rifle and "
                                "hold the angle box to set my zero.",
             "3.1_level": "Hold it level and I'm there! Lean left and you get <b>periwinkle</b>, lean right and it's "
                         "<b>terracotta</b>. No me, no shot~",
             "3.2_foregrounds": "Pick what rides on my level: <b>Match</b> for the stage, <b>Dope</b> for the "
                                     "whole card, <b>Stream</b> from the Kestrel, or <b>Off</b>, just me ♪",
             "3.3_kestrel_stream": "I read the Kestrel about once a second ♪ When my numbers <b>fade</b>, it has "
                                  "stopped answering, so don't shoot on them!",
             "3.4_dope_card": "Pull the whole stage from the Kestrel or your station, or tap a cell and nudge it by 0.1 ♪ <b>Rose</b> "
                             "means I'll ask before anything is cleared!",
             "3.5_timer": "Tap a preset and I'm armed; tap the bar and the clock runs! I count you down with "
                         "beeps, and turn <b>rose</b> for the last 10 s ♪",
             "3.6_settings": "Six rows, and every setting lives in just one of them! A <b>⚠</b> means I'll ask "
                            "before a change that could hurt ♪",
             "4.1_when_something_goes_wrong": "Something's not right? Find the words on my screen here: what "
                                             "they mean, and what to do.",
             "5.1_updating": "Tap <b>Check for update</b> and I answer right away ♪ <b>Install</b> when you're "
                            "ready, and if it fails, nothing changes!",
             "6.1_developers": "My Developer page and my sensor's factory calibration. In normal use you need "
                              "neither ♪"},
        # The level: honey with her picture when level, Claude Code's periwinkle leaning left, Claude's terracotta
        # leaning right, her darkest brown below the edge
        level=dict(field="#f0c27a", left="#b1b9f9", right="#d77757", band="#2b1d18", art="claude_flat.png", crop=(20, 0, 380), land=(-230, 10, 190),
                   names=dict(left="Periwinkle", right="Terracotta", field="Honey", band="Dark brown")),
        # Her key visual and Claude Code's palette: gold (her chain) acts, Claude's terracotta confirms,
        # Claude Code's error rose asks first, her corset ink is neutral
        buttons=[("#f8d77e", "#dcaa3e"), ("#eb9f7f", "#c4603f"), ("#ff8b9c", "#e04d66"), ("#463b40", "#2c2529")],
        action_ink="#2a2024",
        neutral_edge="inset 0 0 0 2px #d8a947,inset 0 0 0 5px rgba(216,169,71,.18)",
        unit=["#120e10", "#120e10", "#fffaf2", "#fffaf2", "#ffb36b", "#1b1518", "#dccab0", "#8f7f74", "#f2627d",
              "#f2627d", "#ffd36a", "#ffcf9a", "#ffa257", "#b0602a", "#2c2529", "#5a4c52", "#b39a7a"],
        words=[("Grey", "Ink"), ("grey", "ink"), ("dark ink", "deepest ink"), ("Red", "Rose"), ("red", "rose"),
               ("Orange: what", "Gold: what"), ("action's orange", "action's gold"), ("Blue", "Orange"),
               ("blue", "orange")],
        tiles=["linear-gradient(180deg,#ffa257,#e8702a)", "#fffdf8", "#ead2ae", "#e6c99a", "#b39a7a"],
        vars=dict(ink="#2a2024", soft="#6e5a52", strong="#c8611e", paper="#fffaf2", edge="#f08a3c",
                  dot1="rgba(240,138,60,.16)", dot2="rgba(216,169,71,.18)", hl="rgba(240,138,60,.32)",
                  tag="linear-gradient(90deg,#2a2024,#4a3a38)", tag_ring="#d8a947", tag_icon="#ffa257",
                  card="#fffdf8", card_line="#ead2ae", th="#fff0dc", th_ink="#b4652c", dash="#ecd5b4",
                  bezel="#1e181b", rim="0 0 0 10px #d8a947", shadow="rgba(120,70,20,.28)",
                  star1="rgba(255,220,170,.5)", star2="rgba(255,200,140,.45)",
                  ribbon="linear-gradient(90deg,#f08a3c,#e8a23c,#d8a947)", ribbon_ink="#fffaf2",
                  ribbon_ring="#2a2024", bubble="#fffdf8", bubble_shadow="#f3c48c",
                  tree_line="#dcbf98", danger_ink="#d9465f", warn="#c98a12"),
        page={"#161618": "#fffaf2", "#f0f0f0": "#2a2024", "#d0d0d4": "#4a3a38", "#d8d8dc": "#4a3a38",
              "#c8c8cc": "#6e5a52", "#b8b8bc": "#6e5a52", "#a8a8ad": "#6e5a52", "#8e8e93": "#b4652c",
              "#2e2e32": "#f0dcc2"},
        deco=claude_deco,
        trims=dict(action=layer(flower("#e8702a")), confirm=layer(heart()),
                   danger=None, neutral=None,
                   pressed=layer(popped_heart("#ff7aa8"))),
    ),
    "deepseek": dict(
        title="DeepSeek orca girl edition", canvas="DeepSeek", icon="✦",
        art={"00_buttons": "deepseek_explain_2.png", "0.1_at_a_glance": "deepseek_wink_2.png",
             "1.1_setting_up": "deepseek_wink_2.png",
             "2.1_compass": "deepseek_focus.png", "2.2_compass_start": "deepseek_focus.png",
             "2.3_compass_moves": "deepseek_focus.png", "2.4_compass_end": "deepseek_cheer.png",
             "2.5_on_the_rifle": "deepseek_focus.png",
             "3.1_level": "deepseek_wink_2.png", "3.2_foregrounds": "deepseek_explain_2.png",
             "3.3_kestrel_stream": "deepseek_wink_2.png", "3.4_dope_card": "deepseek_explain_2.png",
             "3.5_timer": "deepseek_wink_2.png",
             "3.6_settings": "deepseek_explain_2.png",
             "4.1_when_something_goes_wrong": "deepseek_worried.png",
             "5.1_updating": "deepseek_cheer.png",
             "6.1_developers": "deepseek_teach.png",
             "27.1_resolver_tiles": "deepseek_explain_2.png", "27.2_target_card": "deepseek_focus.png",
             "27.3_wind": "deepseek_wink_2.png", "27.4_rifles": "deepseek_teach.png",
             "27.5_weather": "deepseek_cheer.png", "32.1_starting_up": "deepseek_wink_2.png",
             "32.2_did_not_start": "deepseek_worried.png", "34.1_charging_before_start": "deepseek_wink_2.png",
             "34.2_too_flat_to_start": "deepseek_worried.png"},
        say={"34.1_charging_before_start": "Nearly empty? I wait down in the dark sea, just my battery showing, "
                                           "and fill up~ From 10% call me up; at 30% I surface by myself ♡",
             "34.2_too_flat_to_start": "Under 10% I can't swim yet~ I show you my charge and stay off. Plug me in: "
                                       "from 10% a press calls me up, at 30% I swim up by myself.",
             "32.1_starting_up": "I surface first and tell you what I'm waking up~ The ring keeps swimming "
                                 "while I work, then I dive into the level ♡",
             "32.2_did_not_start": "If a part I need won't wake, my ring stops and I tell you which in coral~ Then I "
                                   "start over by myself. Same line every time? That part needs a look ♡",
             "27.1_resolver_tiles": "Swipe right from the level and swim to my target card, then rifles, then "
                                    "the weather~ Set the rifle and the weather just once ♡",
             "27.2_target_card": "One target or a whole stage, it's the same card~ A range, an aim and Set, then "
                                 "<b>Send</b> it to the dope card. <b>Overview</b> shows it all from above ♡",
             "27.3_wind": "One wind for everyone, from a compass bearing! Aim into it and tap Set, and each "
                          "target's row tells you its own clock~",
             "27.4_rifles": "Pick up to six guns from your Kestrel 5700, or send them from Kestrel LiNK~ The "
                            "rifle in use wears a white ring ♡",
             "27.5_weather": "The Kestrel keeps my weather fresh, or you type it in yourself~ I show the density "
                             "altitude I'm using ♡",
             "00_buttons": "One colour, one meaning! <b>Blue</b> does the thing, <b>mint</b> keeps your value, and "
                           "<b>coral</b> means I'll ask first, before anything I can't undo or that could hurt~",
             "0.1_at_a_glance": "Welcome home! The level is home too: swipe out to the timer, the dope card or "
                               "settings, and swipe back again ♡",
             "1.1_setting_up": "Charge me up and give me your Wi-Fi for my updates, then let's swim! Got a "
                              "Kestrel? Pair me with it too ♡",
             "2.1_compass": "Calibrate my compass off the rifle, about a minute~ I only point you somewhere I can "
                           "trust ♡",
             "2.2_compass_start": "Unplug my charger and hold me upright, off the rifle, outdoors. I do this in "
                                 "portrait, whichever way I'm turned~",
             "2.3_compass_moves": "Steering wheel, somersault, revolving door! All the way round each time, and I "
                                 "swim on by myself ♡",
             "2.4_compass_end": "A pass is saved right away! A strong field, and you choose~ Anything else, I tell "
                               "you why and keep the calibration I had~",
             "2.5_on_the_rifle": "Turn my screen upright from behind the rifle, level the rifle, then hold the "
                                "angle box to set my zero ♡",
             "3.1_level": "Level? Then I pop up to wave! Tip left and the sea turns <b>DeepSeek blue</b>, tip right "
                         "and it goes <b>coral</b> ♡",
             "3.2_foregrounds": "On Match, tap the band for the next target and hold it to go back! On "
                                     "<b>Stream</b> I just listen to the Kestrel ♡",
             "3.3_kestrel_stream": "Pair me once in the Kestrel's <b>HUD Connect</b>, then just pick Stream and "
                                  "I'll swim right back to you ♡",
             "3.4_dope_card": "Hold a row to clear one target, or swim to the end for <b>Clear all</b>. Don't "
                             "worry, I always ask first ♡",
             "3.5_timer": "Hold the bar and I'm armed again with my full time. When my bar goes <b>coral</b>, "
                         "swim fast! ♡",
             "3.6_settings": "Every setting has one home in my tree~ Follow the line down from its row and "
                            "you'll find it ♡",
             "4.1_when_something_goes_wrong": "Something's wrong? Find the words on my screen here, with what "
                                             "they mean and what to do~",
             "5.1_updating": "An <b>important</b> update swims straight to you~ Keep me near Wi-Fi while I "
                            "install, then <b>Restart</b> ♡",
             "6.1_developers": "Class is in session~ My Developer page and my sensor's factory calibration. A "
                              "unit in use needs neither ♡"},
        level=dict(field="#c8ecff", left="#4d6bfe", right="#ff8f8f", band="#0f2a5c", art="deepseek_flat.png", crop=(156, 11, 400), land=(-108, 21, 200),
                   names=dict(left="DeepSeek blue", right="Coral", field="Pale aqua", band="Navy")),
        buttons=[("#7d96ff", "#4361f0"), ("#6fe8b4", "#1aa872"), ("#ff8f8f", "#e2506a"), ("#33407a", "#1e2752")],
        neutral_edge="inset 0 0 0 2px rgba(255,255,255,.4)",
        unit=["#060a18", "#060a18", "#f5f9ff", "#f5f9ff", "#8fd3ff", "#0c1230", "#b8c6e8", "#7a86a8", "#ff7f92",
              "#ff7f92", "#ffe08a", "#cfe6ff", "#8fb8ff", "#3651d6", "#1e2752", "#3a4a8a", "#8fa2d8"],
        words=[("an orange", "a QQblue"), ("Orange", "QQBLUE"), ("orange", "QQblue"), ("Blue", "Mint"), ("blue", "mint"), ("QQBLUE", "Blue"),
               ("QQblue", "blue"), ("Grey", "Navy"), ("grey", "navy"), ("dark navy", "deep-sea navy"),
               ("Red", "Coral"), ("red", "coral")],
        tiles=["linear-gradient(180deg,#7d96ff,#4361f0)", "#ffffff", "#cdd9ff", "#b9c8f5", "#8fa2d8"],
        vars=dict(ink="#1b2550", soft="#4f5d86", strong="#3651d6", paper="#f3f8ff", edge="#4d6bfe",
                  dot1="rgba(77,107,254,.12)", dot2="rgba(80,200,230,.16)", hl="rgba(143,211,255,.55)",
                  tag="linear-gradient(90deg,#1e2752,#33407a)", tag_ring="#ffffff", tag_icon="#8fd3ff",
                  card="#ffffff", card_line="#cdd9ff", th="#e6eeff", th_ink="#3651d6", dash="#d6e0fb",
                  bezel="#141a3a", rim="0 0 0 10px #ffffff,0 0 0 12px #9fb4ff", shadow="rgba(40,60,150,.25)",
                  star1="rgba(170,220,255,.55)", star2="rgba(140,180,255,.45)",
                  ribbon="linear-gradient(90deg,#4d6bfe,#5a8cff,#4fc3e8)", ribbon_ink="#ffffff",
                  ribbon_ring="#1b2550", bubble="#ffffff", bubble_shadow="#b9c8f5",
                  tree_line="#aebff0", danger_ink="#d9435f", warn="#c98a12"),
        page={"#161618": "#f3f8ff", "#f0f0f0": "#1b2550", "#d0d0d4": "#2f3a66", "#d8d8dc": "#2f3a66",
              "#c8c8cc": "#4f5d86", "#b8b8bc": "#4f5d86", "#a8a8ad": "#4f5d86", "#8e8e93": "#3651d6",
              "#2e2e32": "#d6e0fb"},
        deco=deepseek_deco,
        trims=dict(action=layer(little_whale("#3651d6"), "right 10px top 10px / 34px 20px no-repeat"),
                   confirm=layer(heart()), danger=None,
                   neutral=layer(lace("#1e2752"), "left 0 bottom 5px / 20px 9px repeat-x"), pressed=layer(bubbles())),
    ),
}


# ---- re-skinning -----------------------------------------------------------------------------------------------------

def reskin(html, t):
    """Every colour to the girl's, the buttons glossed, the fonts rounded."""
    grad, card, line, dashed, dashed_ink = t["tiles"]
    ink = t["vars"]["ink"]
    html = html.replace("background:#2c2c30;border:2px solid #ff9800;color:#fff;font-weight:600",
                        f"background:{grad};color:#fff;font-weight:700;box-shadow:inset 0 2px 0 rgba(255,255,255,.3),"
                        "0 3px 0 rgba(0,0,0,.18)")
    html = html.replace("background:#2c2c30;color:#d0d0d4", f"background:{card};border:2px solid {line};color:{ink};"
                                                            "font-weight:500")
    html = html.replace("border:1px dashed #4a4a4e;color:#6d6d72", f"border:2px dashed {dashed};color:{dashed_ink}")
    html = html.replace('<div class="h">&nbsp;</div>', '<div class="h" style="visibility:hidden">&nbsp;</div>')
    html = level_screens(glossed(html, t), t)
    lv = t["level"]
    unit = dict(zip(ON_UNIT, t["unit"]))
    level = {LEFT: lv["left"], RIGHT: lv["right"], LEVEL: lv["field"], TIMER_RED: unit["#ff5252"]}
    html = map_colours(html, {**unit, **t["page"], **level}, {**unit, **level})
    return html.replace("Inter,sans-serif", "'Zen Maru Gothic',sans-serif")


def glossed(html, t):
    """The unit's buttons in her looks: each meaning's two colours, its trim, and her pressed look."""
    def gloss(m):
        colour = m.group(1).lower()
        if colour == PRESSED:
            return f"background:{t['trims']['pressed']},{colour}"
        if colour not in BUTTONS:
            return m.group(0)
        top, bottom = t["buttons"][BUTTONS.index(colour)]
        ink = f";color:{t['action_ink']}!important" if colour == BUTTONS[0] and t.get("action_ink") else ""
        trim = t["trims"][MEANINGS[BUTTONS.index(colour)]]
        edge = f",{t['neutral_edge']}" if colour == "#424242" else ""
        return (f"background:{trim + ',' if trim else ''}linear-gradient(180deg,{top} 0%,{bottom} 100%);"
                f"box-shadow:inset 0 3px 0 rgba(255,255,255,.25),inset 0 -5px 0 rgba(0,0,20,.22){edge}{ink}")
    return re.sub(r"background:\s*(#[0-9a-fA-F]{6})(?![0-9a-fA-F])", gloss, html)


PAGE_TEXT = "#f0f0f0"          # the real boards' text colour, made for their dark page
VOID = {"area", "br", "col", "embed", "hr", "img", "input", "link", "meta", "source", "wbr"}


def luminance(colour):
    """Relative luminance of #rgb, #rrggbb or rgb(r,g,b); None for anything else."""
    if colour.startswith("rgb"):
        r, g, b = (int(v) for v in re.findall(r"\d+", colour)[:3])
    elif len(colour) == 4:
        r, g, b = (int(c * 2, 16) for c in colour[1:])
    else:
        r, g, b = (int(colour[i:i + 2], 16) for i in (1, 3, 5))
    f = lambda v: v / 255 / 12.92 if v / 255 <= 0.03928 else ((v / 255 + 0.055) / 1.055) ** 2.4
    return 0.2126 * f(r) + 0.7152 * f(g) + 0.0722 * f(b)


def map_colours(html, on_page, on_dark):
    """Each colour to hers by the surface it sits on. The real boards are drawn for a dark page; her page is light, so
    a colour on the page takes her page colour (on_page), but one on a surface that stays dark (the unit's screens, a
    dark box) keeps a colour made for dark (on_dark, or the board's own), so light text stays light there."""
    out, stack = [], []          # stack: (tag, on a dark surface)
    for part in re.split(r"(<[^>]+>)", html):
        if not part.startswith("<") or part.startswith("<!"):
            out.append(HEX.sub(lambda m: on_page.get(m.group(0).lower(), m.group(0)), part))
            continue
        name = re.match(r"</?\s*([a-zA-Z0-9-]+)", part)
        name = name.group(1).lower() if name else ""
        if part.startswith("</"):
            if any(n == name for n, _ in stack):
                while stack and stack.pop()[0] != name:
                    pass
            out.append(part)
            continue
        dark = stack[-1][1] if stack else False
        table = on_dark if dark else on_page
        mapped = HEX.sub(lambda m: table.get(m.group(0).lower(), m.group(0)), part)
        surface = re.search(r"background(?:-color)?:\s*(?:url\([^)]*\)\s*[^,;]*,\s*)*"
                            r"(?:linear-gradient\([^,]*,\s*)?(#[0-9a-fA-F]{3,6}|rgb\([^)]*\))", mapped)
        if surface:
            was_dark, dark = dark, luminance(surface.group(1)) < 0.2
            if dark != (table is on_dark):     # its own surface decides its own colours
                table = on_dark if dark else on_page
                mapped = HEX.sub(lambda m: table.get(m.group(0).lower(), m.group(0)), part)
            if dark and not was_dark and not re.search(r"[;\"]\s*color:", mapped):
                # text that sets no colour inherits her page's dark ink: give it her light text instead
                mapped = mapped.replace('style="', f'style="color:{on_dark.get("#ffffff", PAGE_TEXT)};', 1)
        out.append(mapped)
        if name not in VOID and not part.endswith("/>"):
            stack.append((name, dark))
    return "".join(out)


def rgb(h):
    """A colour written so the colour map can't catch it again."""
    return "rgb({},{},{})".format(*(int(h[i:i + 2], 16) for i in (1, 3, 5)))


def level_screens(html, t):
    """The level in her colours: her picture on the field when level, her darkest tone below a leaning edge."""
    lv = t["level"]
    html = html.replace('fill="#000"></polygon>', f'fill="{rgb(lv["band"])}"></polygon>')
    # Block's dark blocks are the foreground colour too: lay her band under each Block background
    html = re.sub(r'(<svg[^>]*>)(?=(?:(?!</svg>).)*crispEdges)',
                  lambda m: m.group(1) + f'<rect width="100%" height="100%" fill="{rgb(lv["band"])}"></rect>', html,
                  flags=re.S)
    for (w, h), rect in LEVEL_RECTS.items():
        if rect not in html:
            continue
        mid = h // 2                        # the band starts where the Level background's edge sits when level
        if w < h:                           # portrait: the square around her head and hand, its top part
            x, y, side = lv["crop"]
            region = (x, y, side, side * mid / w)
        else:                               # landscape: her head, beside the angle box (its x below 0 pads paper)
            x, y, rh = lv["land"]
            region = (x, y, rh * w / mid, rh)
        buf = io.BytesIO()
        on_field(lv["art"], lv["field"], region, (w, mid)).save(buf, "PNG")
        pic = "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode()
        html = html.replace(rect, f'<rect width="{w}" height="{h}" fill="{rgb(lv["field"])}"></rect>'
                                  f'<image href="{pic}" x="0" y="0" width="{w}" height="{mid}"></image>'
                                  f'<rect y="{mid}" width="{w}" height="{h - mid}" fill="{rgb(lv["band"])}"></rect>')
    return html


def on_field(path, field, region, size):
    """Her flat picture (our key visual, redrawn flat by Qwen's edit route): `region` of it (x, y, w, h; past its
    edges is paper) at `size`, its white paper replaced by the field (her skin is cream: it stays)."""
    art = Image.open(ART / path).convert("RGB")
    x, y, w, h = region
    img = Image.new("RGB", (round(w), round(h)), (255, 255, 255))
    img.paste(art, (-x, -y))
    img = img.resize(size, Image.LANCZOS)
    paper = None
    for ch in img.split():
        cut = ch.point(lambda v: 255 if v > 236 else 0)
        paper = cut if paper is None else ImageChops.multiply(paper, cut)
    paper = paper.filter(ImageFilter.GaussianBlur(0.6))
    return Image.composite(Image.new("RGB", img.size, field), img, paper)


def rename_colours(inner, t):
    """The words that name a colour, outside the tags. The level's colour names go through placeholders first, so the
    theme's own colour words (Blue to Mint...) don't catch them."""
    n = t["level"]["names"]
    # The timer's paused bar stays grey on every theme: its word stays too
    inner = inner.replace('>Paused</td><td>Grey</td>', '>Paused</td><td>QQPAUSED</td>')
    # Old numbers dim, not to her neutral's colour: said as fading before "grey" becomes that colour's name
    names = [("Paused: grey", "Paused: QQpaused"), ("numbers go grey", "numbers fade"), ("numbers turn grey", "numbers fade"), ("Light blue", "QQLEFT"), ("light blue", "QQleft"), ("Light green", "QQFIELD"),
             ("light green", "QQfield"), ("Amber", "QQRIGHT"), ("amber", "QQright"), ("is green", "is QQfield"),
             ("screen green", "screen QQfield"), ("Black", "QQBAND"),
             ("fill the screen with the levelled colour", "show her picture on the levelled colour")]
    def mid_sentence(name):         # "Honey" to "honey", but a name stays a name
        return name if name.startswith("DeepSeek") else name[0].lower() + name[1:]
    back = ([(f"QQ{k.upper()}", v) for k, v in n.items()] + [(f"QQ{k}", mid_sentence(v)) for k, v in n.items()]
            + [("QQPAUSED", "Grey"), ("QQpaused", "grey")])
    parts = re.split(r"(<[^>]+>)", inner)
    for i, p in enumerate(parts):
        if not p.startswith("<"):
            for a, b in names + t["words"] + back:
                p = re.sub(r"\b" + re.escape(a) + r"\b", b, p)
            parts[i] = p
    return "".join(parts)


def sticker(name, height, keep=None):
    """The girl with her white background taken away, a white sticker edge, cut below her gesture with a fade."""
    keep = keep or KEEP.get(name, 0.6)
    img = Image.open(ART / name).convert("RGB")
    w, h = img.size
    # The background: everything near white joined to the border (a white frame around the picture joins it all)
    flood = Image.new("L", (w + 2, h + 2), 255)
    flood.paste(Image.eval(img.convert("L"), lambda v: 255 if v > 232 else 0), (1, 1))
    ImageDraw.floodfill(flood, (0, 0), 128)
    bg = flood.crop((1, 1, w + 1, h + 1)).point(lambda v: 255 if v == 128 else 0)
    subject = Image.eval(bg, lambda v: 255 - v).filter(ImageFilter.MinFilter(3))
    edge = subject.filter(ImageFilter.MaxFilter(17)).filter(ImageFilter.GaussianBlur(1.2))
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    out.paste((255, 255, 255, 255), (0, 0), edge)
    rgba = img.convert("RGBA")
    rgba.putalpha(subject.filter(ImageFilter.GaussianBlur(0.8)))
    out.alpha_composite(rgba)
    box = out.getbbox()
    out = out.crop((box[0], box[1], box[2], box[1] + round((box[3] - box[1]) * keep)))
    fade = Image.new("L", out.size, 255)
    start = round(out.height * 0.8)
    for y in range(start, out.height):
        ImageDraw.Draw(fade).line([(0, y), (out.width, y)], fill=round(255 * (out.height - y) / (out.height - start)))
    out.putalpha(Image.composite(out.getchannel("A"), Image.new("L", out.size, 0), fade))
    out = out.resize((round(out.width * height / out.height), height), Image.LANCZOS)
    buf = io.BytesIO()
    out.save(buf, "PNG")
    return "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode()


# ---- the page --------------------------------------------------------------------------------------------------------

FONTS = ('<link href="https://fonts.googleapis.com/css2?family=M+PLUS+Rounded+1c:wght@400;500;700'
         '&amp;family=Zen+Maru+Gothic:wght@400;500;700&amp;family=Mochiy+Pop+One&amp;family=Montserrat:wght@400;500'
         '&amp;display=swap" rel="stylesheet">')

CSS = """
body{margin:0;background:#fff}
.girl{position:relative;width:1360px;box-sizing:border-box;padding:28px 48px 48px 42px;overflow:hidden;color:{ink};
  font-family:'Zen Maru Gothic',sans-serif;border-left:6px solid {edge};background-color:{paper};
  background-image:radial-gradient(circle at 12px 12px,{dot1} 2.6px,transparent 3px),
                   radial-gradient(circle at 36px 36px,{dot2} 2.2px,transparent 2.6px);background-size:48px 48px}
.girl .content{position:relative;z-index:1}
.girl h1{font-family:'Mochiy Pop One',sans-serif!important;font-weight:400!important;font-size:34px!important;color:{ink};
  display:inline-block;background:linear-gradient(transparent 62%,{hl} 62%)}
.girl .h{display:inline-block;font-family:'M PLUS Rounded 1c',sans-serif;font-weight:700;font-size:13px;letter-spacing:.8px;
  color:#fff!important;background:{tag};padding:5px 14px 5px 12px;border-radius:999px;
  box-shadow:0 0 0 2px {tag_ring},0 3px 0 2px rgba(0,0,0,.14)}
.girl .h::before{content:"{icon}  ";color:{tag_icon}}
.girl .note,.girl .cap2,.girl .steps{color:{soft}!important}
.girl .note b,.girl .steps b{color:{ink}!important;font-weight:700}
.girl table{background:{card};border-radius:18px;overflow:hidden;box-shadow:0 6px 18px rgba(0,0,0,.07);
  border:2px solid {card_line}}
.girl th{background:{th};color:{th_ink}!important;font-weight:700}
.girl td,.girl td[style]{color:{ink}!important;border-bottom:1px dashed {dash}!important}
.girl tr:last-child td{border-bottom:0!important}
.girl .scr{box-shadow:0 0 0 7px {bezel},{rim},0 16px 30px {shadow}!important;border-radius:32px!important;
  background-image:radial-gradient(1.4px 1.4px at 38px 54px,{star1},transparent),
                   radial-gradient(1.2px 1.2px at 210px 120px,{star2},transparent),
                   radial-gradient(1.6px 1.6px at 120px 300px,{star1},transparent),
                   radial-gradient(1.2px 1.2px at 250px 410px,{star2},transparent),
                   radial-gradient(1.3px 1.3px at 400px 60px,{star1},transparent)!important}
.girl .deco{position:absolute;pointer-events:none;z-index:0}
.band{position:relative;height:230px}
.ribbon{position:absolute;left:0;top:44px;display:inline-flex;align-items:center;gap:8px;font-family:'Mochiy Pop One',sans-serif;
  font-size:15px;color:{ribbon_ink};background:{ribbon};padding:7px 18px;border-radius:999px;
  box-shadow:0 0 0 2px {ribbon_ring},0 4px 0 2px rgba(0,0,0,.18)}
.speak{position:absolute;right:-10px;top:-14px;display:flex;align-items:flex-start;gap:16px}
.bubble{position:relative;margin-top:60px;max-width:440px;background:{bubble};border:3px solid {ink};border-radius:26px;
  padding:14px 20px;font-family:'M PLUS Rounded 1c',sans-serif;font-weight:500;font-size:17px;line-height:25px;color:{ink};
  box-shadow:5px 5px 0 {bubble_shadow}}
.bubble b{color:{strong}}
.bubble::after{content:"";position:absolute;right:-22px;top:42px;border:12px solid transparent;border-left:20px solid {ink}}
.bubble::before{content:"";position:absolute;right:-14px;top:45px;border:9px solid transparent;border-left:15px solid {bubble};z-index:1}
.pic{position:relative;z-index:3;filter:drop-shadow(0 8px 10px {shadow})}
.girl .tr li{color:{ink}!important}
.girl .tr li::before,.girl .tr li::after{border-color:{tree_line}!important}
.girl .tr .c,.girl .tr .info,.girl .legend{color:{soft}!important}
.girl .tr .c b,.girl .tr .root,.girl .tr .page,.girl .legend span[style]{color:{strong}!important}
.girl .legend span b{color:{ink}!important}
.girl .tr .reset,.girl .legend b[style*="ff6e6e"]{color:{danger_ink}!important}
.girl .tr .warn::before,.girl .legend b[style*="ffb300"]{color:{warn}!important}
.girl .tr .found{color:{strong}!important;border-color:{strong}!important}
.girl .tr .top{background:{tag}!important;color:#fff!important;box-shadow:0 0 0 2px {tag_ring}}
"""


def css(t):
    out = CSS.replace("{icon}", t["icon"].encode("unicode_escape").decode().replace("\\u", "\\"))
    for k, v in t["vars"].items():
        out = out.replace("{" + k + "}", v)
    return out


def page(t, file, inner, height, say=None, art=None, width=None):
    style = (f"height:{height}px;" if height else "") + (f"width:{width}px" if width else "")
    pic = sticker(art or t["art"][file], 270)
    band = (f'<div class="band"><div class="ribbon">{t["icon"]} {t["title"]}</div>'
            f'<div class="speak"><div class="bubble">{say or t["say"][file]}</div><img class="pic" src="{pic}" height="270"></div></div>')
    return f'<div class="girl" style="{style}">{t["deco"](height or 1800)}<div class="content">{band}{inner}</div></div>'


def html_of(t, title, root, extra=""):
    return (f'<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><title>{title}</title>{FONTS}'
            f'<style>{reskin(layout.CSS, t)}{css(t)}{extra}</style></head><body>{root}</body></html>\n')


def measure(png):
    img = Image.open(png).convert("RGB")
    for y in range(img.height - 1, -1, -1):
        if img.getpixel((2, y)) != (255, 255, 255):
            return y + 1
    raise RuntimeError("no page found")


def canvas_html(t, title, root, height, extra="", width=1360):
    """The board as the design canvas's .dc.html, as build.py writes the real ones."""
    props = json.dumps({"$preview": {"width": width, "height": height}})
    return ("<!doctype html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
            f"<title>{title}</title>\n<script src=\"./support.js\"></script>\n</head>\n<body>\n<x-dc>\n<helmet>\n"
            f"{FONTS}\n<style>\n{reskin(layout.CSS, t)}{css(t)}{extra}\n</style>\n</helmet>\n{root}\n</x-dc>\n"
            f"<script type=\"text/x-dc\" data-dc-script data-props='{props}'>\n"
            "class Component extends DCLogic {\n  renderVals() {\n    return {};\n  }\n}\n</script>\n</body>\n</html>\n")


def with_landscape_level(inner):
    """Board 3.1 shows landscape only leaning; here she shows in landscape too: a row of the Level background, level
    and leaning, before the row on the first reading."""
    def shot(bg, angle, caption):
        return f'<div>{screens.level("L", bg, "match", angle)}<div class="cap2">{caption}</div></div>'
    land = layout.row(
        layout.col(456, layout.head("LANDSCAPE, LEVEL"), shot("level_level", "0", "Level")),
        layout.col(456, layout.head("&nbsp;"), shot("level_right", "3", "Level, leaning right")),
        layout.col(280, layout.note("<b>Landscape:</b> level, her face sits beside the angle box; leaning, the "
                                    "leaning side's colour fills the screen above an edge sloping with the cant.", 0)))
    anchor = layout.row(layout.col(280, layout.head("BEFORE THE FIRST READING")))[:-len("</div></div>")]
    assert anchor in inner, "board 3.1 no longer has its first-reading row"
    return inner.replace(anchor, land + anchor)


# Boards 3.2 and 3.3 draw their screens leaning 2 degrees right; here these are level, so she shows under them. Board
# 3.2's Dope stays leaning, in her lean colour: its rows over her picture could not be read. Board 3.5 shows her on
# the armed timer only; its running states stay leaning
LEVELLED = {
    "3.2_foregrounds": {"r2_layer_fg0": ("P", "match", {}), "r2_layer_fg1": ("P", None, {}),
                             "r2_stream_live": ("P", "stream", {}), "r3_layer_fg0": ("L", "match", {})},
    "3.3_kestrel_stream": {"r2_stream_live": ("P", "stream", {}), "r3_stream_live": ("L", "stream", {}),
                          "r2_stream_lost": ("P", "stream", {"state": "waiting"})},
    "3.5_timer": {"r2_timer_armed": ("P", "match", {"timer": True}), "r3_timer_armed": ("L", "match", {"timer": True})},
}


def with_level_screens(file, inner):
    for name, (kind, fg, kw) in LEVELLED.get(file, {}).items():
        leaning = screens.SCREENS[name]()
        assert leaning in inner, f"board {file} no longer shows {name}"
        inner = inner.replace(leaning, screens.level(kind, "level_level", fg, "0", **kw))
    return inner


def manual_boards():
    return [(file, build.CANVAS_NAMES[file], title, inner) for file, title, inner in build.all_boards()]


def resolver_boards():
    """ADR-027's boards: file, canvas name, title and HTML, from the script in that ADR's folder."""
    folder = HERE.parents[2] / "docs" / "developments_plans" / "ADR-027-resolver_screens" / "boards"
    sys.path.insert(0, str(folder))
    import resolver_boards as rb     # noqa: E402
    return [(file, canvas_name, title, inner) for file, canvas_name, title, inner in rb.BOARDS]


BOOT = HERE.parents[2] / "docs" / "developments_plans" / "ADR-032-boot_sequence" / "boards"


def boot_boards():
    """ADR-032's board: the boot screen, from the script in that ADR's folder."""
    sys.path.insert(0, str(BOOT))
    import boot_boards as bb     # noqa: E402
    return [(file, canvas_name, title, inner) for file, canvas_name, title, inner in bb.BOARDS]


CHARGING = HERE.parents[2] / "docs" / "developments_plans" / "ADR-034-low_battery_start" / "boards"


def charging_boards():
    """ADR-034's boards: the charging and too-flat screens, from the script in that ADR's folder. They keep the
    Standard layout in every skin, the colour map giving them hers; her boot screen, with her picture, comes in at 10%
    (with_boot_screens)."""
    sys.path.insert(0, str(CHARGING))
    import charging_boards as cb     # noqa: E402
    return [(file, canvas_name, title, inner) for file, canvas_name, title, inner in cb.BOARDS]


def with_boot_screens(file, inner, t):
    """The boot screen in her skin: her picture where the unit's name is, what it is starting on her darkest tone."""
    if not file.startswith(("32.", "34.")):     # ADR-034's board ends on her boot screen
        return inner
    sys.path.insert(0, str(BOOT))
    import boot_boards as bb     # noqa: E402
    lv = t["level"]

    def picture(kind):
        """Her level's picture, cut as level_screens cuts it: the boot screen shows the one the unit has."""
        w, h = bb.TOP[kind]
        if kind == "P":
            x, y, side = lv["crop"]
            region = (x, y, side, side * h / w)
        else:
            x, y, rh = lv["land"]
            region = (x, y, rh * w / h, rh)
        buf = io.BytesIO()
        on_field(lv["art"], lv["field"], region, (w, h)).save(buf, "PNG")
        return (f'<img src="data:image/png;base64,{base64.b64encode(buf.getvalue()).decode()}" width="{w}" '
                f'height="{h}" style="display:block">')
    tops = {"P": picture("P"), "L": picture("L")}
    for kind in ("P", "L"):
        for (caption, value), failed in [(step, False) for step in bb.STEPS] + [(bb.FAILED, True)]:
            standard = bb.boot(kind, caption, value, failed=failed)
            if standard in inner:
                inner = inner.replace(standard, bb.boot(kind, caption, value, tops[kind], rgb(lv["band"]), failed))
    if file == "32.1_starting_up":
        assert "with the firmware's version" in inner, f"board {file} no longer says what its boot screen shows"
        inner = inner.replace("with the firmware's version", "with her picture and the firmware's version")
    return inner


# ---- the planning station (ADR-035) ---------------------------------------------------------------------------------
# Its boards are drawn in her skin by the station's own script (station_boards.set_skin: the colours by role, her face
# beside the station's one-line words, her picture on the empty Match page); here they get her page and her words.
STATION = HERE.parents[2] / "docs" / "developments_plans" / "ADR-035-planning_station" / "boards"
# Her picture and words for each board, by its file: the boards' order is the menu tree's and may change again.
STATION_ART = {
    "claude": {"35.0_station_tree": "teach", "35.0_station_first": "tablet", "35.1_station_match": "tablet",
               "35.2_station_stage": "explain_2", "35.10_station_plan": "teach",
               "35.3_station_ranges": "sight", "35.7_station_change": "focus", "35.15_station_timer": "stopwatch",
               "35.16_station_truing": "cheer", "35.14_station_ipsc": "focus", "35.13_station_practice": "binoculars",
               "35.4_station_weather": "kestrel", "35.5_station_rifles": "wink_0", "35.12_station_settings": "wink_0",
               "35.17_station_ideas": "explain_2", "35.18_station_frame": "teach", "35.8_station_keys": "tap",
               "35.9_station_extremes": "worried", "35.11_station_motion": "explain_2",
               "35.20_station_rail_moods": "cheer", "35.22_station_agent": "explain_2",
               "35.23_station_start": "wink_0", "35.24_station_apps": "tap",
               "35.25_station_networks": "teach", "35.26_station_missing": "explain_2",
               "35.27_station_link": "wink_0", "35.28_station_corner": "tap",
               "35.29_station_resolver": "teach", "35.30_station_targets": "binoculars",
               "35.31_station_waiting": "tap", "35.32_station_matchbook": "focus", "35.33_station_compass": "teach",
               "35.34_station_xero": "aim"},
    "deepseek": {"35.0_station_tree": "teach", "35.0_station_first": "wink_2", "35.1_station_match": "tablet",
                 "35.2_station_stage": "rifle_screen", "35.10_station_plan": "teach",
                 "35.3_station_ranges": "aim", "35.7_station_change": "focus", "35.15_station_timer": "stopwatch",
                 "35.16_station_truing": "cheer", "35.14_station_ipsc": "focus", "35.13_station_practice": "cheer",
                 "35.4_station_weather": "wink_2", "35.5_station_rifles": "rifle_up", "35.12_station_settings": "wink_2",
                 "35.17_station_ideas": "explain_2", "35.18_station_frame": "teach", "35.8_station_keys": "explain_2",
                 "35.9_station_extremes": "worried", "35.11_station_motion": "explain_2",
                 "35.20_station_rail_moods": "cheer", "35.22_station_agent": "teach",
                 "35.23_station_start": "wink_2", "35.24_station_apps": "teach",
                 "35.25_station_networks": "tablet", "35.26_station_missing": "teach",
                 "35.27_station_link": "rifle_screen", "35.28_station_corner": "wink_2",
                 "35.29_station_resolver": "aim", "35.30_station_targets": "tablet",
                 "35.31_station_waiting": "rifle_screen", "35.32_station_matchbook": "focus",
                 "35.33_station_compass": "explain_2", "35.34_station_xero": "tablet"},
}
STATION_SAY = {
    "claude": {
        "35.0_station_tree":
            "Everything starts from my first page ♪ Each page sits under the one that opens it, its actions "
            "in the order you'll use them.",
        "35.0_station_first":
            "I always open here ♪ Your targets, the resolver, a dope card, the weather, your rifles and my settings, one "
            "tap each. A yellow tag on Settings: there's a new me.",
        "35.1_station_match":
            "The whole match on one page, a card a stage ♪ The next stage to shoot waits at the bottom right. A "
            "yellow tag means look here!",
        "35.2_station_stage":
            "The holds, big enough for arm's length ♪ <b>Send</b>, then Pull on the rifle. Once it's there, "
            "your calls take How to shoot's place.",
        "35.10_station_plan":
            "How to shoot is your call: dial each, dial once and hold, or hold them all ♪ I keep your plan and do "
            "the sums; I never choose. Write yourself a note, and I'll show it at the line.",
        "35.3_station_ranges":
            "My resolver, as the unit has it, just bigger ♪ Type each target's range in its row, aim its "
            "direction, then set the wind on my clock.",
        "35.7_station_change":
            "The match director changed a stage? Change it here as they say ♪ Pull a target, move its shots, "
            "then send it again.",
        "35.15_station_timer":
            "I time your whole squad, stage by stage ♪ Three seconds, a beep, and my clock runs. Got the official "
            "time? Just type it in.",
        "35.16_station_truing":
            "Where your shots went tells me how fast the rifle really is ♪ I always offer the correction, and "
            "never use it until you say <b>Keep</b>.",
        "35.14_station_ipsc":
            "IPSC has no dope, so the stage is its plan ♪ Pick one of the agent's or tap out your own, then walk "
            "it a place at a time.",
        "35.13_station_practice":
            "From here to there, every so many metres ♪ I work out the whole card: send it to the rifle, or print it for "
            "your pocket.",
        "35.4_station_weather":
            "Where my weather comes from, and ten minutes of wind ♪ The wind in use is taken from those readings, "
            "over 2, 5 or 10 minutes.",
        "35.5_station_rifles":
            "Bring your rifles from the Kestrel 5700 or Kestrel LiNK, as many as you like ♪ Type to find one. "
            "Before one goes, I ask.",
        "35.12_station_settings":
            "My own settings: the list on the left, the open one beside it ♪ My skin is in <b>Screen</b>: "
            "Standard, Claude or DeepSeek.",
        "35.17_station_ideas":
            "Ideas nobody asked for, drawn so you can judge them ♪ Each from what I already know, a small step on "
            "a page I already have.",
        "35.18_station_frame":
            "Every page of mine is built the same: a row along the top, the page under it ♪ Each place has a "
            "fixed size, so nothing gets wordy.",
        "35.20_station_rail_moods":
            "On the range with you, ear muffs on ♪ A thumbs-up when your stage is on the rifle, and a worried look "
            "when something needs you.",
        "35.22_station_agent":
            "When I'm at work on your match, my name's up top ♪ And if a new match file meets your change, you pick.",
        "35.23_station_start":
            "I'm up as soon as the screen is ♪ If I need a moment my ring turns, and a bar fills when I know how long "
            "it takes.",
        "35.24_station_apps":
            "Tap one to read about it, then Load ♪ I keep your settings on the card, and a finger on the screen at "
            "switch-on brings you back here.",
        "35.25_station_networks":
            "Just like your phone ♪ Tap a network and type its password, once. I remember each one, so home and the "
            "range both just work.",
        "35.26_station_missing":
            "Forget me in your bag and I switch myself off ♪ On an empty battery too, with your files safe. And agents "
            "come in only when you let them.",
        "35.27_station_link":
            "Say yes on the rifle once, and we find each other every time after ♪ I send the stage; it waits until you "
            "tap Pull.",
        "35.28_station_corner":
            "Tap my top right corner, on any page ♪ My radios, a restart, and lights out: my power button can't tell me "
            "when you press it, so this one does.",
        "35.29_station_resolver":
            "What do I hold now, and what if the wind picks up? ♪ One target, my biggest numbers, and everything they "
            "stand on right under them. Now brings the Kestrel's wind back.",
        "35.30_station_targets":
            "Three plates on a quiet afternoon, or a whole match? ♪ Type the plates in yourself. For the match, hand the "
            "book to your agent and it fills me in.",
        "35.31_station_waiting":
            "I sent your stage, now where did it go? ♪ Look beside the tilt on your rifle: tap it there, then Pull. Your "
            "old holds stay until you do.",
        "35.32_station_matchbook":
            "The paper says 20 rounds here and 16 there? I don't guess ♪ I show you both on that stage. Ask the match "
            "director, then tap it off.",
        "35.33_station_compass":
            "Dizzy yet? ♪ Down on the table, then three times all the way round: wheel, somersault, door. I beep at each, and "
            "then I know my north.",
        "35.34_station_xero":
            "The Xero did the measuring, I only read it ♪ Pick today's string and your rifle has its real speed. Three shots? "
            "I'll tell you how little they say.",
        "35.8_station_keys":
            "Enter presses what's ringed and Esc is Back, on every page ♪ Press keys and the ring shows where they "
            "act. Backspace takes back what you typed, or takes you back.",
        "35.9_station_extremes":
            "Too many stages, words too long, a file written badly, or no match file at all? I have a rule for "
            "each, drawn here ♪",
        "35.11_station_motion":
            "One look for each state, on every page ♪ And I only move where it tells you something you'd "
            "otherwise miss.",
    },
    "deepseek": {
        "35.0_station_tree":
            "It all starts on my first page~ Each page sits under the one that opens it, its actions in the order "
            "you'll use them ♡",
        "35.0_station_first":
            "I always wake up here~ Your targets, the resolver, a dope card, the weather, your rifles, my settings, one "
            "tap each. A yellow tag on Settings means there's a new me ♡",
        "35.1_station_match":
            "Your whole match, one card a stage~ The next stage to shoot waits bottom right. A yellow tag means "
            "look here ♡",
        "35.2_station_stage":
            "The holds are my biggest numbers~ Tap <b>Send</b>, then Pull on the rifle. Once they're across, the "
            "squad's timer or your calls step in ♡",
        "35.10_station_plan":
            "Dial each, dial once and hold, or hold them all? Your call~ I keep your plan and do the sums, but I "
            "never choose. Leave yourself a little note, and I'll hold it up at the line ♡",
        "35.3_station_ranges":
            "The same resolver as the unit, just bigger~ Type each range right in its row, aim each direction, "
            "then turn the wind on my clock ♡",
        "35.7_station_change":
            "Stage changed on the day? Change it as the director says~ Pull a target, move its shots, then "
            "send it again ♡",
        "35.15_station_timer":
            "Your whole squad on my clock~ Three seconds, a beep, off you go. Got the official time? Type it in "
            "instead ♡",
        "35.16_station_truing":
            "Where your shots went tells me the rifle's real speed~ I always offer the correction, and never apply "
            "it until you say <b>Keep</b> ♡",
        "35.14_station_ipsc":
            "No dope in IPSC, so the stage is its plan~ Pick one of the agent's or tap out your own, then walk it "
            "place by place ♡",
        "35.13_station_practice":
            "Pick from, to and how far apart, and I fill in the whole card~ Send it to the rifle, or print one for your "
            "pocket ♡",
        "35.4_station_weather":
            "Where my weather comes from, and the wind of the last ten minutes~ The wind I use is taken over 2, 5 "
            "or 10 of them ♡",
        "35.5_station_rifles":
            "Bring rifles from your Kestrel 5700 or Kestrel LiNK, as many as you like~ Type to find one. I ask "
            "before one goes ♡",
        "35.12_station_settings":
            "My settings: the list on the left, the open one beside it~ Pick my skin in <b>Screen</b>: "
            "Standard, Claude or DeepSeek ♡",
        "35.17_station_ideas":
            "Some ideas nobody asked for, drawn so you can judge~ Each from what I already know, a small step on a "
            "page I already have ♡",
        "35.18_station_frame":
            "Every page I show is built the same~ A row along the top, the page under it, each place a fixed "
            "size so nothing gets wordy ♡",
        "35.20_station_rail_moods":
            "Glasses on, ears covered, watching your page from the top row~ Thumbs up when it's on the rifle, and "
            "I'll fret with you when something's wrong ♡",
        "35.22_station_agent":
            "See the agent's name up top? It's busy with your match~ If its new file meets your change, you choose ♡",
        "35.23_station_start":
            "Waking up by the sea~ If I need a moment my ring turns, and a bar tells you just how far I am ♡",
        "35.24_station_apps":
            "Off to another app? I'll keep your things on the card~ Switch on with a finger on the screen and you're "
            "back at this list ♡",
        "35.25_station_networks":
            "Tell me the password once and I'll remember~ At home or at the range, I find my own way onto the net ♡",
        "35.26_station_missing":
            "Left me in the bag? I'll switch off by myself~ Before the battery dies, too, and your files stay safe. "
            "Agents only visit when you say so ♡",
        "35.27_station_link":
            "One yes on the rifle and we're linked~ I send the stage over, and it waits there for your Pull ♡",
        "35.28_station_corner":
            "Poke my top right corner, any page~ Radios, a restart, or good night. My real power button never tells me "
            "it was pressed, so press me here ♡",
        "35.29_station_resolver":
            "One target: what do I hold, and what if the wind gets up? My biggest numbers, everything behind them in "
            "reach~ Tap Now and the Kestrel's wind is back ♡",
        "35.30_station_targets":
            "A few plates? Type them in, just ranges~ A whole match? Let your agent read the book, and I'll have every "
            "stage waiting ♡",
        "35.31_station_waiting":
            "Your stage is on the rifle already~ See it beside the tilt? Tap it, then Pull. Until then I don't touch your "
            "holds ♡",
        "35.32_station_matchbook":
            "The book says two things? I caught it~ Both are on the stage, just as printed. Once the match director has "
            "told you, tap it and it's gone from there ♡",
        "35.33_station_compass":
            "Put me down, hands off~ Then three full turns until I beep. Near steel I say so and keep what I knew before, "
            "unless you tell me to save it ♡",
        "35.34_station_xero":
            "Match the number once, then I fetch the sessions whenever you ask~ I never touch what's on the Xero. And the "
            "Kestrel's speed is one tap away if you want it back ♡",
        "35.8_station_keys":
            "Enter presses what's ringed and Esc is Back, on every page~ Press a key and the ring shows where it "
            "acts. Backspace takes back what you typed, or takes you back ♡",
        "35.9_station_extremes":
            "More than a page holds, words too long, a broken file~ I have a rule for each, drawn here from files "
            "made to break me ♡",
        "35.11_station_motion":
            "Every state has one look, on every page~ I only move when it tells you something you might miss ♡",
    },
}
STATION_CSS = """
.girl .sb .scr{border-radius:6px!important;box-shadow:0 0 0 3px {edge},0 12px 26px {shadow}!important}
.girl .sb .scr:not([data-bd]){background-image:none!important}
.girl .sb{font-family:'Zen Maru Gothic',sans-serif}
.girl .sb .scr{font-family:'IBM Plex Sans Condensed',sans-serif;font-weight:500}
.girl .sb .rnd{border-radius:50%!important;box-shadow:none!important}
.girl .sb .unit .scr{font-family:Montserrat,sans-serif;font-weight:400;border-radius:32px!important;
  box-shadow:0 0 0 7px {bezel},{rim},0 16px 30px {shadow}!important}
"""


def station_boards(girl):
    """ADR-035's boards in her skin: file, canvas name, title and HTML, with her words and picture for each."""
    sys.path.insert(0, str(STATION))
    import station_boards as sb     # noqa: E402
    import proposal_boards as pb    # noqa: E402
    sb.set_theme("light")
    sb.set_skin(girl)
    out = []
    for file, canvas_name, title, make in sb.BOARDS + pb.BOARDS:
        sb.SMALL.clear()
        art = f"{girl}_{STATION_ART[girl][file]}.png"
        if not (ART / art).exists():          # a picture still to be made: her explaining one stands in
            art = f"{girl}_explain_2.png"
        out.append((file, canvas_name, title, skinned_with_unit(make(), THEMES[girl], sb), STATION_SAY[girl][file], art))
    return out, sb


def skinned_with_unit(html, t, sb):
    """A station's board in her skin; the unit's own screens on it (proposal_boards.unit_snap marks them) as the unit
    wears her: her picture on a levelled one, her buttons, her colours."""
    lv = t["level"]
    unit = {**dict(zip(ON_UNIT, t["unit"])), LEFT: lv["left"], RIGHT: lv["right"], LEVEL: lv["field"]}
    parts = re.split(r"<!--/?unit-->", html)        # outside, a unit's screen, outside...
    return "".join(map_colours(level_screens(glossed(part, t), t), unit, unit) if i % 2 else sb.skinned(part)
                   for i, part in enumerate(parts))


# ---- the shot timer (ADR-036) ---------------------------------------------------------------------------------------
# Its screens are put in her skin by the timer's own script (timer_boards.skin_timer: no yellow or blue but a button's
# arc, her face while it waits for the beep); here the boards' frame and the unit's screens on them take her colours
# (the frame as the station's, the unit's as the unit wears her), and she gets her page and her words.
TIMER = HERE.parents[2] / "docs" / "developments_plans" / "ADR-036-shot_timer" / "boards"
TIMER_ART = {
    "claude": ["teach", "stopwatch", "focus", "stopwatch", "explain_2", "wink_0", "binoculars", "tap", "teach",
               "explain_2", "teach", "cheer"],
    "deepseek": ["teach", "stopwatch", "aim", "stopwatch", "explain_2", "wink_2", "rifle_up", "rifle_screen", "teach",
                 "explain_2", "teach", "cheer"],
}
TIMER_SAY = {
    "claude": [
        "Two timers on one face, IPSC and PRS, for the officer ♪ A run is worked on my two buttons alone. The Companion, "
        "just for you, comes after.",
        "One face for every timer ♪ The number that matters in the middle, and on my rim, beside each button, what it "
        "does right now.",
        "Blue once and I'm ready; once more on the officer's call, and I close my eyes and wait with you for the beep ♪ "
        "Every shot I hear is timed; the last one is your time.",
        "I count your stage time down where you can see it, warn you before the end, and call time with a long beep ♪ "
        "Yellow marks a hit.",
        "I beep at the tone you hear best through earmuffs, and learn to hear your bay, not the next one ♪ My speaker "
        "is small, so it's measured first.",
        "Few settings: I'm a timer ♪ My skin is in <b>Screen</b>. And the times you shouldn't trust me are drawn here, "
        "so you see them.",
        "On your bag or the barricade, I listen for the officer's beep and start your rifle's unit on it ♪ Their "
        "timer stays the official one.",
        "The unit's stage timer, just as it is, with one more start: when I hear the officer's beep ♪ Every start it "
        "has today stays.",
        "I'm always in one state, and that state alone says what my face shows and what each button does ♪",
        "The unit and I share one armed state and one stage ♪ Whichever of us moves it, the other follows over the "
        "link.",
        "The unit has these, so I should too ♪ Give me your Wi-Fi with your phone, see that I'm charging, and choose when I "
        "close my eyes.",
        "This one's mine ♪ I close my eyes to listen for the beep, peek up while you shoot, and laugh only at a "
        "clean stage. Every number stays where you'd look for it.",
    ],
    "deepseek": [
        "Two timers, one face~ IPSC and PRS for the officer. A run needs only my two buttons, and the Companion, just "
        "for you, comes later ♡",
        "One face for every timer~ The number in the middle, and on my rim, beside each button, what it does right "
        "now ♡",
        "Blue once and I'm ready, blue again and I hold my breath with you for the beep~ Every shot I hear is timed, and "
        "the last one is your time ♡",
        "I count the stage down where you can see me, warn you near the end, then a long beep for time~ Yellow marks "
        "each hit ♡",
        "I beep at the tone that carries best through earmuffs, and learn to hear your bay, not the next~ My speaker "
        "is small, so it's measured first ♡",
        "Just a few settings, I'm a timer~ Pick my skin in <b>Screen</b>. When you shouldn't trust me, I show it ♡",
        "Stick me on your bag~ I listen for the officer's beep, start your rifle's unit on it, and keep your own "
        "shots ♡",
        "The unit's timer stays as it is~ It just gets one more way to start: when I hear the officer's beep ♡",
        "I'm always in exactly one state~ It alone says what my face shows and what each button does ♡",
        "The unit and I share one armed state and one stage~ Whoever moves it, the other follows over the link ♡",
        "The unit taught me these~ Scan my code to give me your Wi-Fi, see me charging, and pick when I doze off ♡",
        "My own timer~ Eyes closed means I'm listening for the beep, I peek up while you shoot, and a clean stage "
        "makes me laugh ♡ Your numbers stay right where they were.",
    ],
}


def timer_boards(girl, t):
    """ADR-036's boards in her skin: file, canvas name, title and HTML, with her words and picture for each."""
    sys.path.insert(0, str(TIMER))
    import timer_boards as tb       # noqa: E402
    sb = tb.sb
    sb.set_theme("light")
    sb.set_skin(girl)
    frame = {k: v for k, v in zip(sb.ROLES, sb.SKINS[girl]["colours"])}
    lv = t["level"]
    unit = {**dict(zip(ON_UNIT, t["unit"])), LEFT: lv["left"], RIGHT: lv["right"], LEVEL: lv["field"]}
    out = []
    for i, (file, canvas_name, title, make) in enumerate(tb.BOARDS + [tb.HER_BOARD]):
        sb.SMALL.clear()
        inner = level_screens(glossed(tb.EXTRA + make(), t), t)
        out.append((file, canvas_name, title, map_colours(inner, frame, unit), TIMER_SAY[girl][i],
                    f"{girl}_{TIMER_ART[girl][i]}.png"))
    return out, tb


def main():
    ap =argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("girl", choices=sorted(THEMES))
    ap.add_argument("--canvas", type=pathlib.Path, help="also write the canvas's .dc.html files here")
    ap.add_argument("--resolver", action="store_true", help="the resolver's boards (ADR-027) instead of the manual's")
    ap.add_argument("--boot", action="store_true", help="the boot screen's board (ADR-032) instead of the manual's")
    ap.add_argument("--charging", action="store_true", help="the charging boards (ADR-034) instead of the manual's")
    ap.add_argument("--station", action="store_true", help="the planning station's boards (ADR-035)")
    ap.add_argument("--timer", action="store_true", help="the shot timer's boards (ADR-036; on its branch)")
    ap.add_argument("--only", help="with --station or --timer: only the boards whose file name starts with this")
    args = ap.parse_args()
    t = THEMES[args.girl]
    chrome = build.find_chrome()
    OUT.mkdir(exist_ok=True)
    if args.station:
        return station_main(args, t, chrome)
    if args.timer:
        return timer_main(args, t, chrome)
    chosen = (resolver_boards() if args.resolver else boot_boards() if args.boot else
              charging_boards() if args.charging else manual_boards())
    for file, canvas_name, title, inner in chosen:
        if file not in t["say"]:
            continue
        if file == "3.1_level":
            inner = with_landscape_level(inner)
        inner = with_boot_screens(file, inner, t)
        inner = reskin(rename_colours(with_level_screens(file, inner), t), t)
        html = OUT / f"{args.girl}_{file}.html"
        png = OUT / f"{args.girl}_{file}.png"
        html.write_text(html_of(t, title, page(t, file, inner, None)), encoding="utf-8")
        build.shoot(chrome, html, png, 6000)
        height = measure(png)
        root = page(t, file, inner, height)
        html.write_text(html_of(t, title, root), encoding="utf-8")
        build.shoot(chrome, html, png, height)
        if args.canvas:
            args.canvas.mkdir(parents=True, exist_ok=True)
            (args.canvas / f"{t['canvas']}{canvas_name}.dc.html").write_text(
                canvas_html(t, title, root, height), encoding="utf-8")
        print(png, height)


def station_main(args, t, chrome):
    boards, sb = station_boards(args.girl)
    boards_main(args, t, chrome, boards, sb.FONT_LINK + sb.art_style(), sb.overflows)


def timer_main(args, t, chrome):
    boards, tb = timer_boards(args.girl, t)
    boards_main(args, t, chrome, boards, tb.sb.FONT_LINK, tb.checks)


def boards_main(args, t, chrome, boards, head, check):
    """ADR-035's or ADR-036's boards in her skin, on her page: 1280 px screens, so her page is wider; each checked as
    that ADR's own boards are (words under 24 px, words cut or spilling, and on the timer, off the round)."""
    extra = STATION_CSS
    for k, v in t["vars"].items():
        extra = extra.replace("{" + k + "}", v)
    width = 1376
    for file, canvas_name, title, inner, say, art in boards:
        if args.only and not file.startswith(args.only + "_"):
            continue
        inner = f'{head}<div class="sb">{inner}</div>'
        html = OUT / f"{args.girl}_{file}.html"
        png = OUT / f"{args.girl}_{file}.png"
        html.write_text(html_of(t, title, page(t, file, inner, None, say, art, width), extra), encoding="utf-8")
        build.shoot(chrome, html, png, 16000, width)
        height = measure(png)
        root = page(t, file, inner, height, say, art, width)
        html.write_text(html_of(t, title, root, extra), encoding="utf-8")
        build.shoot(chrome, html, png, height, width)
        if args.canvas:
            args.canvas.mkdir(parents=True, exist_ok=True)
            (args.canvas / f"{t['canvas']}{canvas_name}.dc.html").write_text(
                canvas_html(t, title, root, height, extra, width), encoding="utf-8")
        over = check(chrome, html)
        print(png, height, f"flags: {len(over)} {over[:6]}" if over else "")


if __name__ == "__main__":
    main()
