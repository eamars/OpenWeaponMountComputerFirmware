"""The case study of the PRS Barricade Skills Stage (skills_stage.py) as the girls shoot it: Claude-chan the spotter
with the hand unit, in her skin; DeepSeek-chan the shooter with the gun unit on her rifle, in hers. The same stage,
holds and screens as the standard poster, laid out around the two of them.

    python docs/user_manual/case_studies/skills_stage_girls.py [--canvas DIR]

Renders docs/user_manual/build/girls_case_skills_stage.png (and its HTML); --canvas also writes the canvas's
.dc.html. Each screen wears its owner's skin by the editions' own re-skin (editions/girl_boards.py); the girls are
stickers cut from editions/art (made by editions/make_girls.py). Python from the venv at the repo root."""
import argparse
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / "editions"))

import skills_stage as ss                                                       # noqa: E402  (puts the board kit on the path)
import build                                                                    # noqa: E402
import girl_boards as gb                                                        # noqa: E402
import layout                                                                   # noqa: E402

FILE = "girls_case_skills_stage"
CANVAS_NAME = "GirlsCaseSkillsStage"
TITLE = "Case study, the girls' edition: the Skills Stage, as a team"
CL, DS = gb.THEMES["claude"], gb.THEMES["deepseek"]

# The page: her paper and ink, both girls' colours in its dots, tags and rules
INK, SOFT = "#2b2440", "#5d5675"
ORANGE, BLUE = "#e8702a", "#4361f0"
DUO = dict(icon="♪", vars={**CL["vars"], "ink": INK, "soft": SOFT, "strong": "#c8561a", "paper": "#fffaf6",
                           "edge": ORANGE, "dot1": "rgba(240,138,60,.14)", "dot2": "rgba(77,107,254,.12)",
                           "hl": "rgba(143,211,255,.55)", "tag": f"linear-gradient(90deg,{ORANGE},{BLUE})",
                           "tag_ring": "#ffffff", "tag_icon": "#fff3c4", "card": "#ffffff", "card_line": "#ebe2f5",
                           "th": "#f6f0ff", "th_ink": "#5b46c8", "dash": "#e8def5"})


# ---- the pieces, in the girls' colours ------------------------------------------------------------------------------

def hand(html):
    """A screen of Claude-chan's hand unit, in her skin."""
    return f'<div class="cl">{gb.reskin(html, CL)}</div>'


def gun(html):
    """A screen of DeepSeek-chan's gun unit, in hers."""
    return f'<div class="ds">{gb.reskin(html, DS)}</div>'


def light(svg, extra=None):
    """A picture drawn for the dark board, redrawn for her light page."""
    swap = {"#1f1f22": "#ffffff", ss.INK: INK, "#9e9e9e": "#a59fc0", "#bdbdbd": "#6f6a8a", "#3a3a3e": "#efe9f8",
            "#5a5a5e": "#cfc8e2", ss.DIM: SOFT, "#ff9800": ORANGE, "#161618": "#ffffff",
            'font-family="Inter,sans-serif"': 'font-family="\'Zen Maru Gothic\',sans-serif"'}
    swap.update(extra or {})
    for a, b in swap.items():
        svg = svg.replace(a, b)
    return svg


def pic(name, height, keep=None):
    return f'<img class="pic" src="{gb.sticker(name, height, keep)}" height="{height}" alt="">'


def say(words, tail="left", colour=ORANGE):
    """Her words in a bubble, its tail towards her."""
    return f'<div class="say say-{tail}" style="--who:{colour}">{words}</div>'


def owner(words, colour):
    return f'<div class="owner" style="background:{colour}">{words}</div>'


# ---- the poster ------------------------------------------------------------------------------------------------------

HERO = (
    '<div class="hero">'
    f'<div class="ribbon">❀ Claude-chan &amp; DeepSeek-chan ♡ A case study</div>'
    '<div class="hero-text">'
    '<h1>The Skills Stage,<br>as a team!</h1>'
    '<p class="lead">The 2024 PRS barricade skills stage, near then far, from the brief to the last shot. Claude-chan '
    'spots and plans it on her <b>hand unit</b>; DeepSeek-chan shoots it with the <b>gun unit</b> on her rifle. The '
    'holds go from one to the other, and the rifle is never pointed at a target before the beep.</p>'
    '<div class="roles">'
    f'<div class="role" style="--who:{ORANGE}"><b>Claude-chan, the spotter</b>Ranges from the brief, directions by '
    'pointing her unit, the wind and the weather from the Kestrel, the holds worked out.</div>'
    f'<div class="role" style="--who:{BLUE}"><b>DeepSeek-chan, the shooter</b>The level, the dope card and the '
    'timer on her rifle. On the line it shows the level and the time, nothing more.</div>'
    '</div></div>'
    '<div class="hero-pics">'
    f'<div class="hero-girl" style="left:0">{say("I spot and plan, then send the holds to her rifle ♪", "down")}'
    f'{pic("claude_binoculars.png", 400, 0.75)}</div>'
    f'<div class="hero-girl" style="left:330px">{say("And I shoot! Level, holds in mind, beep~ ♡", "down", BLUE)}'
    f'{pic("deepseek_rifle_up.png", 400, 0.8)}</div>'
    '</div></div>')

STAGE = ('<div class="card">' +
         layout.row(layout.col(620, layout.head("OUR STAGE FROM ABOVE"),
                               light(ss.stage_from_above(), {'fill="#fff"></circle>': 'fill="#4a4560"></circle>'})),
                    layout.col(556, layout.head("THE BARRICADE, FROM BEHIND"),
                               light(ss.barricade()).replace('width="604" height="300"', 'width="556" height="276"'),
                               ss.COURSE.replace('width:604px', 'width:556px')), gap=32, top=0) + '</div>')


def carry(who, colour, sticker_, items):
    """Her card of what she carries: her picture and name, then her things in a row, a radio link among them where one
    runs."""
    cards = "".join(f'<div class="item"><div class="item-pict">{light(pict)}</div><b>{name}</b><span>{line}</span>'
                    f'</div>' if name else f'<div class="item-link" style="margin-left:-{line}px">{light(pict)}</div>'
                    for pict, name, line in items)
    return (f'<div class="carry" style="--who:{colour}"><div class="carry-who">{sticker_}'
            f'<div class="carry-name">{who}</div></div><div class="items">{cards}</div></div>')


# The holds' link leaps from her hand unit, at the right of her card, to the gun unit, at the left of DeepSeek-chan's;
# it sits at the gadgets' height: the card's border and padding, her picture's row, and its margin
_PIC_H = 150
_LINK_W = 110
_BACK = 88                  # from her hand unit's picture to her card's edge; the gun unit's is 22 inside its card
CARRY = ('<div style="margin-top:36px"><div class="h">WHAT WE CARRY</div>'
         f'<div style="position:relative;display:flex;gap:{_LINK_W}px;margin-top:14px">' +
         carry("Claude-chan's", ORANGE, pic("claude_explain_2.png", _PIC_H, 0.62), [
             (ss.icon("binoculars"), "Binoculars", "To find the targets, read the wind and call hits."),
             (ss.icon("kestrel"), "Kestrel 5700", "The wind's speed and gust, and the weather."),
             (ss.radio("weather", 64 + 66), None, 66),          # back to the Kestrel's picture
             (ss.icon("hand_unit"), "The hand unit", "Target card, wind, holds. It points; the rifle never does.")]) +
         carry("DeepSeek-chan's", BLUE, pic("deepseek_explain_2.png", _PIC_H, 0.62), [
             (ss.icon("gun_unit"), "The gun unit", "Level, dope card, timer. No compass needed."),
             (ss.rifle(150), "The rifle", "6.5 Creedmoor, 140 gr, 863&nbsp;m/s, zero 97&nbsp;m; a first focal plane scope in mil."),
             (ss.icon("bags"), "Bags", "One on the barricade, one under the stock.")]) +
         f'<div style="position:absolute;left:calc(50% - {_LINK_W // 2 + _BACK}px);top:{2 + 18 + _PIC_H + 10}px">'
         f'{light(ss.radio("holds", _BACK + _LINK_W + 22, _BACK + 55, _BACK + 55))}</div>'
         '</div></div>')


def step(n, name, when, who, words, does, hand_=None, gun_=None, strip=None, send=False):
    """One step as a card: her picture and her words, then the screens, each unit in its owner's skin, and what
    happens, in a line under them."""
    head = (f'<div class="step-head"><span class="step-n">Step {n}</span><span class="step-name">{name}</span>'
            f'<span class="step-when">{when}</span></div>')
    girl = f'<div class="who">{who}{words}</div>'
    gun_tag = "DeepSeek-chan" if (gun_ or "").startswith('<div class="waiting">') else "DeepSeek-chan&#39;s gun unit"
    if strip:
        body = (f'<div><div class="lane-l">{owner("DeepSeek-chan&#39;s gun unit", BLUE)}</div>'
                f'<div class="lane">{"".join(strip)}</div></div>')
    else:
        arrow = ('<svg class="send" width="56" height="40" viewBox="0 0 56 40" aria-hidden="true">'
                 f'<path d="M2 20 L46 20" stroke="{ORANGE}" stroke-width="5" stroke-linecap="round"></path>'
                 f'<path d="M36 8 L50 20 L36 32" fill="none" stroke="{BLUE}" stroke-width="5" stroke-linecap="round" '
                 'stroke-linejoin="round"></path></svg>' if send else "")
        body = (f'<div style="width:600px"><div class="lane-l">{owner("Claude-chan&#39;s hand unit", ORANGE)}</div>'
                f'<div class="lane">{"".join(hand_)}</div></div>'
                f'<div style="width:280px;position:relative">{arrow}'
                f'<div class="lane-l">{owner(gun_tag, BLUE)}</div>{gun_}</div>')
    return (f'<div class="card step">{head}<div class="step-body">{girl}{body}</div>'
            f'<p class="does">{does}</p></div>')


def waiting(name, words):
    """DeepSeek-chan while her unit has nothing to do: herself, where its screen would be."""
    return (f'<div class="waiting">{pic(name, 300, 0.72)}'
            f'{say(words, "up", BLUE)}</div>')


A, B = ss.A, ss.B
STEPS = (
    step(1, "Before the match", "At home, or at the car",
         pic("claude_wink_0.png", 250, 0.62),
         say("I fetch our rifle from the Kestrel and calibrate my compass far from her rifle. Then we pair, once ♪"),
         "Each unit's role is set once: In the hand, On the rifle. On the rifle, DeepSeek-chan holds the angle box to "
         "set the level's zero (board 2.5).",
         [ss.shot(hand(ss.role(0)), "Settings › Unit › This unit is"),
          ss.shot(hand(ss.rifles()), "Our rifle, read from the Kestrel")],
         ss.shot(gun(ss.set_zero()), "On the rifle: hold the angle to set the zero")),
    step(2, "The stage brief", "At the stage, before the squad starts",
         pic("claude_teach.png", 250, 0.9),
         say("A at 400 yd, B at 500, near then far, 1:45. I type the yards just as the brief says ♪"),
         "Add target twice, and each range in yards: 1 yd a press, 10 held.",
         [ss.shot(hand(ss.range_editor()), "Range, in the brief's yards"),
          ss.shot(hand(ss.range_unit()), "Settings › Stage › Range in")],
         waiting("deepseek_wink_2.png", "In the rack, chamber flag in~")),
    step(3, "The walk-through", "Behind the line, while others shoot",
         pic("claude_sight.png", 250, 0.75),
         say("Flat at my chest, screen up, and I sight along my top edge, like a compass. Set! ♪"),
         "Each target gets its direction and inclination from the hand unit. Nobody points a rifle.",
         [ss.shot(hand(ss.aim(A)), "Aim at A: 335°, level"), ss.shot(hand(ss.aim(B)), "Aim at B: 337°, 2° right")],
         waiting("deepseek_explain_2.png", "Watching the others' trace ♡")),
    step(4, "In the hole", "Two shooters before her",
         pic("claude_kestrel.png", 250, 0.7),
         say("Kestrel up into the wind, then I point where it comes from. Overview shows our stage from above ♪"),
         "The Kestrel gives the wind's speed and gust and the weather (25 °C, 1015 hPa); the hand unit gives where "
         "it comes from, measured by the same compass as the targets, so its error cancels.",
         [ss.shot(hand(ss.wind_aim()), "From 310°: 11:00 on A's line"),
          ss.shot(hand(ss.overview()), "Overview, downrange up")],
         waiting("deepseek_rifle_screen.png", "Off the rack, getting ready~")),
    step(5, "On deck", "Next to shoot",
         pic("claude_tap.png", 250, 0.7),
         say("Both holds worked out! One last look at the flags, then <b>Send</b> to her rifle ♪"),
         "The gun unit beeps twice: its dope card holds A and B. DeepSeek-chan reads them and keeps them in mind; on "
         "the line her unit shows the level and the time only.",
         [ss.shot(hand(ss.card_solved()), "The card: both holds"),
          ss.shot(hand(ss.card_end_sent()), "Send to the rifle")],
         ss.shot(gun(ss.gun_dope()), "Received: A and B"), send=True),
    step(6, "The timer", "On deck, rifle in hand",
         pic("deepseek_rifle_screen.png", 250, 0.7),
         say("1:45 for this stage~ I hold 1:30, +5 s three times, Done, and tap it. Armed! ♡", colour=BLUE),
         "Swipe down from the level to the timer; hold a preset to change its time; tap it to arm. The level comes "
         "back with the full bar. Then she dials A's holds on her turrets: 1.7 up, 0.2 left.",
         strip=[ss.shot(gun(ss.timer_tile(["1:30", "2:00", "1:00"])), "The three presets"),
                ss.shot(gun(ss.kit.editor(None, "1:45", "-5 s", "+5 s")), "Hold 1:30: +5 s three times"),
                ss.shot(gun(ss.gun_run(("armed", 1.0, "1:45"))), "Tap 1:45: armed")]),
    step(7, "Shooter up", "Her run",
         pic("deepseek_aim.png", 210, 0.85),
         say("At the beep I press my button and go! My colour says the cant. A is dialled, right in the centre; B is 0.8 up ♡", colour=BLUE),
         "Port arms, 2 yd behind, magazine in, bolt back. The button starts the time with two short beeps; three "
         "beeps at 30 s left, two at 20, one at 10; the bar turns red for the last 10 s. A tap on the bar pauses it, "
         "and after the run a tap arms it again and her turrets go back to zero. Claude-chan calls the hits, then "
         "clears her card.",
         strip=[ss.shot(gun(ss.gun_run(("running", 0.5, "0:52"), "level_right", "2")), "Running, canted 2° right"),
                ss.shot(gun(ss.gun_run(("running", 0.25, "0:26"), "level_level", "0")), "Level: her picture"),
                ss.shot(gun(ss.gun_run(("last", 0.07, "0:07"), "level_level", "0")), "The last 10 s: the bar red")]),
)

SCOPE = ('<div class="card" style="display:flex;gap:36px;align-items:flex-start">' +
         f'<div>{layout.head("THE HOLDS IN HER SCOPE")}<div style="margin-top:14px">{ss.reticle()}</div></div>'
         '<div style="flex:1">' +
         layout.note("<b>Dial the near one, hold the far one.</b> On deck she dials A's holds on the turrets, 1.7 "
                     "up and 0.2 left: A then sits in the centre. B is 0.8 higher (2.5 less 1.7) and needs the same "
                     "wind: on the 0.8 mark, on the stem. One hold to remember. In a first focal plane scope the marks are mil at "
                     "every magnification; each circle is drawn at its true size: 8 in is 0.56 mil at 400 yd, 0.44 "
                     "mil at 500.", 40) +
         layout.note("<b>Hold the gust.</b> B is 0.44 mil wide. The gust, 1 m/s more than the wind, moves the hold "
                     "by about 0.06 mil at A and 0.08 at B: rounded, A stays 0.2 and B goes from 0.2 to 0.3. In a gust, "
                     "A is unchanged and B takes 0.1 left as well.") +
         layout.note(f"<b>The holds</b> are the resolver's, worked out on a unit for {ss.RIFLE} ({ss.RIFLE_LINE}), "
                     "25 °C, 1015 hPa station pressure, 36 % humidity, the wind 1.5 m/s gusting 2.5 from 310°. The "
                     "stage is the 2024 PRS rules' skills stage, option 2 (Near-Far).") +
         '<div class="cheer">'
         f'<div>{pic("claude_cheer.png", 260)}</div>'
         f'{say("Stage done! Clear all, and on to the next ♪", "west")}'
         f'<div>{pic("deepseek_cheer.png", 260)}</div></div>'
         '</div></div>')

INNER = HERO + STAGE + CARRY + "".join(STEPS) + SCOPE

CSS = """
.girl .card{background:#fff;border:2px solid #ebe2f5;border-radius:28px;padding:24px;margin-top:28px;
  box-shadow:0 8px 22px rgba(60,40,120,.08)}
.hero{position:relative;height:560px}
.hero .ribbon{top:8px}
.hero-text{position:absolute;left:0;top:70px;width:560px}
.hero h1{font-size:44px!important;line-height:54px;margin:0}
.lead{font-size:16px;line-height:25px;color:#5d5675;margin:16px 0 0}
.lead b{color:#2b2440}
.roles{display:flex;flex-direction:column;gap:12px;margin-top:22px}
.role{background:#fff;border:2px solid var(--who);border-left-width:10px;border-radius:18px;padding:10px 16px;
  font-size:14px;line-height:21px;color:#5d5675}
.role b{display:block;color:var(--who);font-family:'M PLUS Rounded 1c',sans-serif;font-size:16px;margin-bottom:2px}
.hero-pics{position:absolute;left:600px;top:0;width:680px;height:560px}
.hero-girl{position:absolute;bottom:0;width:340px;display:flex;flex-direction:column;align-items:center}
.say{position:relative;background:#fff;border:3px solid var(--who);border-radius:22px;padding:10px 16px;
  font-family:'M PLUS Rounded 1c',sans-serif;font-weight:500;font-size:15px;line-height:22px;color:#2b2440;
  box-shadow:4px 4px 0 rgba(60,40,120,.12);z-index:4}
.say b{color:var(--who)}
.say-down{margin-bottom:-8px;max-width:270px}
.say-down::after{content:"";position:absolute;left:50%;bottom:-19px;margin-left:-10px;border:10px solid transparent;
  border-top:16px solid var(--who)}
.say-up{margin-top:-6px}
.say-up::after{content:"";position:absolute;left:50%;top:-19px;margin-left:-10px;border:10px solid transparent;
  border-bottom:16px solid var(--who)}
.say-west::after{content:"";position:absolute;left:-19px;top:50%;margin-top:-10px;border:10px solid transparent;
  border-right:16px solid var(--who)}
.say-left{margin-top:-6px}
.say-left::after{content:"";position:absolute;left:50%;top:-19px;margin-left:-10px;border:10px solid transparent;
  border-bottom:16px solid var(--who)}
.carry{flex:1;background:#fff;border:2px solid var(--who);border-radius:28px;padding:18px 20px;
  box-shadow:0 8px 22px rgba(60,40,120,.08)}
.carry-who{display:flex;align-items:flex-end;gap:12px;height:150px;margin:0 0 10px}
.carry-name{font-family:'Mochiy Pop One',sans-serif;font-size:20px;color:var(--who)}
.items{display:flex;gap:18px}
.item{flex:1;display:flex;flex-direction:column;gap:6px;font-size:13px;line-height:19px;color:#5d5675}
.item-pict{height:72px;display:flex;align-items:center}
.item-link{flex:none}
.item b{font-family:'M PLUS Rounded 1c',sans-serif;font-size:15px;color:#2b2440}
.step-head{display:flex;align-items:baseline;gap:14px;margin-bottom:18px}
.step-n{font-family:'Mochiy Pop One',sans-serif;font-size:14px;color:#fff;
  background:linear-gradient(90deg,#e8702a,#4361f0);padding:5px 14px;border-radius:999px}
.step-name{font-family:'Mochiy Pop One',sans-serif;font-size:24px;color:#2b2440}
.step-when{font-size:14px;color:#5d5675}
.step-body{display:flex;gap:40px;align-items:flex-start}
.who{width:250px;flex:none;display:flex;flex-direction:column;align-items:center}
.lane{display:flex;gap:40px}
.lane-l{height:34px}
.owner{display:inline-block;color:#fff;font-family:'M PLUS Rounded 1c',sans-serif;font-weight:700;font-size:13px;
  padding:4px 12px;border-radius:999px}
.send{position:absolute;left:-48px;top:250px;z-index:5}
.does{margin:18px 0 0;font-size:14px;line-height:21px;color:#5d5675}
.waiting{display:flex;flex-direction:column;align-items:center;padding-top:20px}
.cheer{display:flex;align-items:flex-end;justify-content:center;gap:10px;margin-top:30px}
.cheer .say{margin-bottom:120px}
.cl .scr{box-shadow:0 0 0 7px #1e181b,0 0 0 10px #d8a947,0 16px 30px rgba(120,70,20,.28)!important}
.ds .scr{box-shadow:0 0 0 7px #141a3a,0 0 0 10px #ffffff,0 0 0 12px #9fb4ff,0 16px 30px rgba(40,60,150,.25)!important}
"""


def deco(height):
    """Both girls' things across the page: her blossoms and petals, the other's bubbles and whales."""
    d = [gb.blossom(1270, 640, 60, .5, 10), gb.blossom(-14, 1500, 70, .45, 30), gb.blossom(1280, 2600, 54, .45, 5),
         gb.blossom(-10, 3900, 64, .45, 40), gb.blossom(1280, height - 300, 60, .5, 20),
         gb.petal(1230, 760, 20, 40), gb.petal(20, 2100, 18, 120), gb.petal(1300, 3300, 20, 200),
         gb.bubble(1290, 1100, 20), gb.bubble(1310, 1060, 10), gb.bubble(4, 2900, 18), gb.bubble(1290, 4300, 16),
         gb.bubble(10, height - 500, 14), gb.whale(1180, 30, 90, True, .55), gb.whale(560, 520, 60, False, .4),
         gb.sparkle(540, 30, 24, "#d8a947"), gb.sparkle(1320, 1900, 18, "#8fd3ff"), gb.sparkle(20, 3400, 20, "#f08a3c")]
    return "".join(d)


def page(height):
    style = f"height:{height}px" if height else ""
    return f'<div class="girl" style="{style}">{deco(height or 6000)}<div class="content">{INNER}</div></div>'


def html_of(root):
    return (f'<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><title>{TITLE}</title>{gb.FONTS}'
            f'<style>{layout.CSS}{gb.css(DUO)}{CSS}</style></head><body>{root}</body></html>\n')


def canvas_html(root, height):
    props = json.dumps({"$preview": {"width": 1360, "height": height}})
    return ("<!doctype html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
            f"<title>{TITLE}</title>\n<script src=\"./support.js\"></script>\n</head>\n<body>\n<x-dc>\n<helmet>\n"
            f"{gb.FONTS}\n<style>\n{layout.CSS}{gb.css(DUO)}{CSS}\n</style>\n</helmet>\n{root}\n</x-dc>\n"
            f"<script type=\"text/x-dc\" data-dc-script data-props='{props}'>\n"
            "class Component extends DCLogic {\n  renderVals() {\n    return {};\n  }\n}\n</script>\n</body>\n</html>\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--canvas", type=pathlib.Path, help="also write the canvas's .dc.html here")
    args = ap.parse_args()
    chrome = build.find_chrome()
    build.OUT.mkdir(exist_ok=True)
    html = build.OUT / f"{FILE}.html"
    png = build.OUT / f"{FILE}.png"
    html.write_text(html_of(page(None)), encoding="utf-8")
    build.shoot(chrome, html, png, 8000)
    height = gb.measure(png)
    root = page(height)
    html.write_text(html_of(root), encoding="utf-8")
    build.shoot(chrome, html, png, height)
    if args.canvas:
        args.canvas.mkdir(parents=True, exist_ok=True)
        (args.canvas / f"{CANVAS_NAME}.dc.html").write_text(canvas_html(root, height), encoding="utf-8")
        (args.canvas / "sizes.json").write_text(json.dumps({FILE: height}, indent=1))
    print(FILE, height, png)


if __name__ == "__main__":
    main()
