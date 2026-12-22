"""ADR-036's boards: a shot timer on the M5Stack StopWatch (SKU C152), its round screen drawn at its real size.

    venv/Scripts/python docs/developments_plans/ADR-036-shot_timer/boards/timer_boards.py [--canvas DIR] [--only 36.2]

The frame, the fonts and the board check are the planning station's (ADR-035's station_boards.py): one look across
the station and the timer. Boards 36.0 to 36.5, 36.8 and 36.10 are approved (2026-12-22); 36.6, 36.7 and 36.9 are
proposals, ADR-037's. The screen is AMOLED, so it is black with
light words, as the unit's is; the boards around it are bright, as the station's are."""
import argparse
import base64
import json
import math
import pathlib
import re
import sys

STATION = pathlib.Path(__file__).resolve().parents[2] / "ADR-035-planning_station" / "boards"
sys.path.insert(0, str(STATION))
import station_boards as sb                                                     # noqa: E402
import build                                                                    # noqa: E402
from layout import col, head, note, row, table, title                           # noqa: E402
from screens import CHECK, DANGER, GREY, box, confirm as unit_confirm, level as level_screen, page_p                                    # noqa: E402

# ---- the device ------------------------------------------------------------------------------------------------------
# A 1.75 inch round AMOLED, 466 x 466 px: 44.45 mm across, so 0.095 mm a pixel (266 ppi). The case is 52 mm across.
D, R = 466, 233
MM = 44.45 / D
BEZEL = round((52.0 - 44.45) / 2 / MM)                  # the case around the screen, at the screen's scale: 40 px
DEV = D + 2 * BEZEL
# The type at the timer's distances, by the FAA's visual angles (as the station, ADR-035): in the hand at 40 cm a word
# that is acted on or warns is 28 px at 16', so 32; captions 24. The PRS countdown is read from the rifle, 1 to 1.5 m:
# its figures are the largest that fit inside the time ring.
CAP, BODY, VALUE, NUM = 24, 32, 48, 140
FONT = sb.FONT
CAPTION, SOFT, TAG_BG, LIVE, AMBER = sb.CAPTION, sb.SOFT, sb.TAG_BG, sb.LIVE, sb.AMBER
ORANGE = "#ff9800"
# The looks of a target, by what a tap does (the unit's board 00): orange for the screen's one main action, red for what
# asks first, grey for the rest; under a finger any of them is PRESSED. ACTION_INK is written one step off white, so a
# skin gives it its own.
ACTION, ACTION_INK, PRESSED, SWITCH_OFF = "#f57c00", "#fffffe", "#212121", "#616161"
# The buttons as the case has them: yellow at 10:30, blue at 1:30, the red power button at 8 o'clock (degrees
# clockwise from 12). On the screen a button's job is written on the rim beside it, in an arc of its own colour.
YELLOW, BLUE, POWER = "#ffc21a", "#2f80ed", "#e53935"
Y_AT, B_AT, P_AT = -45, 45, 240
HINT_R = 198                    # the button words' baseline; nothing else is drawn past it beside a button
RING_R = 172                    # the PRS time ring

DOWN = ('<svg width="22" height="14" viewBox="0 0 22 14" style="display:inline-block;margin-left:10px;'
        'vertical-align:4px"><path d="M2 2 L11 11 L20 2" fill="none" stroke="#fff" stroke-width="3.2" '
        'stroke-linecap="round" stroke-linejoin="round"/></svg>')
TICK = CHECK.replace("<svg", '<svg style="display:inline-block;vertical-align:-2px;margin-left:10px"')
WORKING = sb.WORKING


# ---- the skins (ADR-028 on the unit; on the timer, ADR-036 "Skins") ------------------------------------------------
# Standard, Claude and DeepSeek, chosen in the timer's settings. Each colour of the screen, by its role, to hers, as
# on the unit's dark screens; but no yellow or blue may be drawn but a button's arc, so Claude's gold and DeepSeek's
# blue stay off: her orange line is Claude's orange and DeepSeek's mint. The buttons' arcs, the look-here tag, the
# green of a live link and the case are the same in every skin. In her skin the screens are arranged around her
# ("her timer", board 36.10).
TIMER_ROLES = ["#000", "#000000", "#fff", "#ffffff", CAPTION, GREY, "#3a3a3e", "#2c2c30", "#9a9a96", DANGER, ORANGE,
               "#8a8a8e", "#5c5c60", "#55555a", SOFT, LIVE, ACTION, ACTION_INK, PRESSED, SWITCH_OFF]
TIMER_SKINS = {
    "claude": ["#120e10", "#120e10", "#fffaf2", "#fffaf2", "#dccab0", "#463b40", "#3a2f33", "#2c2529", "#8f7f74",
               "#e04d66", "#ffb36b", "#b39a7a", "#6a5a5e", "#6a5a5e", "#f0e2cc", "#8cc34a", "#ffb36b", "#2a2024",
               "#1b1518", "#6e5c64"],
    "deepseek": ["#060a18", "#060a18", "#f5f9ff", "#f5f9ff", "#c4cde6", "#2b3150", "#262c48", "#1e2340", "#7a86a8",
                 "#e2506a", "#6fe8b4", "#8a94b8", "#4a5278", "#4a5278", "#e2e8f6", "#8cc34a", "#6fe8b4", "#060a18",
                 "#0c1230", "#5a648c"],
}
# The live link's green is the same in every skin; written one step off (#8cc34a) so the editions' map of the unit's
# colours, where it is the level's green, leaves it alone
HEX36 = re.compile(r"#(?:[0-9a-fA-F]{6}|[0-9a-fA-F]{3})(?![0-9a-fA-F])")


def skin_timer(html_):
    """A timer screen in her skin: each role colour to hers, in one pass."""
    if sb.SKIN == "standard":
        return html_
    table = {k.lower(): v for k, v in zip(TIMER_ROLES, TIMER_SKINS[sb.SKIN])}
    return HEX36.sub(lambda m: table.get(m.group(0).lower(), m.group(0)), html_)


def polar(r, deg, c=R):
    a = math.radians(deg)
    return c + r * math.sin(a), c - r * math.cos(a)


def arc(r, a0, a1, c=R):
    (x0, y0), (x1, y1) = polar(r, a0, c), polar(r, a1, c)
    return f"M{x0:.1f} {y0:.1f} A{r} {r} 0 {1 if a1 - a0 > 180 else 0} 1 {x1:.1f} {y1:.1f}"


_IDS = [0]


def _hint(at, colour, words):
    """A button's job on the rim beside it: a short arc of the button's colour, its word along the rim."""
    _IDS[0] += 1
    pid = f"rim{_IDS[0]}"
    return (f'<path d="{arc(R - 5, at - 13, at + 13)}" stroke="{colour}" stroke-width="7" fill="none" '
            f'stroke-linecap="round"/><path id="{pid}" d="{arc(HINT_R, at - 42, at + 42)}" fill="none"/>'
            f'<text fill="#fff" style="font-size:{BODY}px"><textPath href="#{pid}" startOffset="50%" '
            f'text-anchor="middle">{words}</textPath></text>')


def cap_shape(deg, colour, w=48, h=20):
    x, y = polar(DEV / 2 - 3, deg, DEV / 2)
    return box(round(x - w / 2), round(y - h / 2), w, h, "",
               f"background:{colour};border-radius:7px;transform:rotate({deg}deg)")


def device(inner, yellow=None, blue=None, status="82%", svg="", label=""):
    """The StopWatch from the front, its screen at 466 px. yellow and blue: what each button does here (None: nothing,
    and nothing is written). status: the top's words (the battery). svg: drawn over the screen in its pixels."""
    sb.SMALL.extend(int(n) for n in re.findall(r"font-size:(\d+)px", inner + svg) if int(n) < CAP)
    hints = (_hint(Y_AT, YELLOW, yellow) if yellow else "") + (_hint(B_AT, BLUE, blue) if blue else "")
    top = tc(26, status, CAP, CAPTION) if status else ""
    marks = "y" * bool(yellow) + "b" * bool(blue)
    if sb.SKIN != "standard" and 'class="her"' not in inner:      # her face at half behind every other page
        inner = her_backdrop() + inner
    scr = skin_timer(
        f'<div class="scr rnd" data-hints="{marks}" style="position:absolute;left:{BEZEL}px;top:{BEZEL}px;'
        f'width:{D}px;height:{D}px;border-radius:50%;overflow:hidden;background:#000;color:#fff;'
        f'font-family:{FONT},sans-serif;font-weight:500;font-variant-numeric:tabular-nums">{inner}{top}'
        f'<svg width="{D}" height="{D}" style="position:absolute;left:0;top:0;pointer-events:none">{svg}{hints}'
        f'</svg></div>')
    case = box(0, 0, DEV, DEV, "", "border-radius:50%;background:#2a2a2e;box-shadow:inset 0 0 0 2px #45454a")
    caps = cap_shape(Y_AT, YELLOW) + cap_shape(B_AT, BLUE) + cap_shape(P_AT, POWER)
    return (f'<div style="position:relative;width:{DEV}px;height:{DEV}px;flex:none">{caps}{case}{scr}</div>' +
            (f'<div class="h" style="margin-top:16px">{label}</div>' if label else ""))


# ---- what goes on the screen -----------------------------------------------------------------------------------------

def tc(y, words, size=BODY, colour="#fff", lh=None, x=0, w=D):
    """Words centred across the screen from y (the line's top)."""
    lh = lh or round(size * (1.0 if size >= 100 else 1.25))
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;text-align:center;font-size:{size}px;'
            f'line-height:{lh}px;color:{colour};white-space:nowrap">{words}</div>')


# Every timer's face has one layout: the number at one size, its figures centred on the screen's centre both ways
# (Plex's figures sit 0.53 of the size down a line as tall as the size, so the line starts 4 px higher), a caption
# above it and one line under it, the name at the foot.
NUM_TOP = R - NUM // 2 - 4
CAP_Y, LINE_Y, PILL_Y = 124, 298, 348


def number(words, colour="#fff"):
    return tc(NUM_TOP, words, NUM, colour, lh=NUM)


def middle(words, size=96):
    """Words in the number's place, centred as the number is, when there is no number to show yet."""
    return tc(R - size // 2 - 4, words, size, lh=size)


def tag(words, size=BODY):
    return sb.tag(words, size)


def tap(x, y, w, h, inner, bg=GREY, radius=None):
    """A touch target (the board check holds it to 96 px and inside the round)."""
    r = radius if radius is not None else 22
    return box(x, y, w, h, inner, f"background:{bg};border-radius:{r}px;box-sizing:border-box;--tap:1;")


def centred(words, size=BODY, colour="#fff", sub="", sub_colour=CAPTION):
    return sb.centred(words, size, colour, sub, sub_colour, CAP)


def pill(words):
    """The one way into the menu: the timer's name at the foot of the screen, a tap opens what it can change."""
    return tap(R - 110, PILL_Y, 220, 96, centred(f"{words}{DOWN}"), radius=48)


ROW_H, ROW_GAP, ROW_Y0, ROW_MAX = 96, 8, 104, 330
KEEP_TOP, KEEP_ROUND = HINT_R - 8, R - 8      # above the middle, clear of the button words; below, of the round


def fit(y, h=ROW_H):
    """A target's x and width at y: as wide as the round allows (Wear OS's round lists narrow toward the edge),
    clear of the button words above the middle. Its corners' rounding is allowed for."""
    half = ROW_MAX / 2
    for edge in (y, y + h):
        dy = edge - R
        limit = KEEP_TOP if dy < 0 else KEEP_ROUND
        if abs(dy) < limit:
            half = min(half, (limit ** 2 - dy ** 2) ** 0.5 + 5)
    w = 2 * int(half)
    return R - w // 2, w


def row_at(i, y0=ROW_Y0):
    y = y0 + i * (ROW_H + ROW_GAP)
    return (y, *fit(y))


def list_row(i, label, value="", colour="#fff", y0=ROW_Y0, bg=GREY):
    """A setting: what it is, and under it its value now; the whole row is the target."""
    y, x, w = row_at(i, y0)
    if value:
        inner = sb.stacked([(label, CAP, CAPTION), (value, BODY, colour)], pad=24)
    else:
        inner = sb.stacked([(label, BODY, colour)], pad=24)
    return tap(x, y, w, ROW_H, inner, bg)


def action_row(i, label, value="", y0=ROW_Y0, bg=ACTION):
    """The screen's one main action, in orange, its words in one ink."""
    y, x, w = row_at(i, y0)
    lines = [(label, CAP, ACTION_INK), (value, BODY, ACTION_INK)] if value else [(label, BODY, ACTION_INK)]
    return tap(x, y, w, ROW_H, sb.stacked(lines, pad=24), bg)


# The unit's mark of a setting that can do harm; white, for a yellow mark on the timer is a button's
CAREFUL = ('<svg width="28" height="25" viewBox="0 0 28 25" style="display:inline-block;margin-left:7px;vertical-align:-3px">'
           '<path d="M14 0 C15.2 0 16 .7 16.6 1.7 L27.4 21 C28.4 23 27.4 25 25.2 25 H2.8 C.6 25 -.4 23 .6 21 L11.4 1.7 '
           f'C12 .7 12.8 0 14 0 Z" fill="#fff"/><path d="M14 8 V14.5 M14 19 V19.1" stroke="{GREY}" stroke-width="3.6" '
           'stroke-linecap="round"/></svg>')


def switch_row(i, label, on, value="", careful=False, y0=ROW_Y0):
    """On or off, the whole row the target: the unit's switch, orange when on. value: how it stands, never on or off. A name
    too long to stand beside the switch and the mark takes two lines, as on the unit."""
    y, x, w = row_at(i, y0)
    names = [(name, BODY, "#fff") for name in (label + (CAREFUL if careful else "")).split("\n")]
    words = [(label, CAP, CAPTION), (value, BODY, "#fff")] if value else names
    knob = f"left:{4 if not on else 28}px;background:{ACTION_INK if on else '#fff'}"
    switch = box(w - 24 - 58, (ROW_H - 34) // 2, 58, 34, f'<div style="position:absolute;top:4px;width:26px;height:26px;'
                 f'border-radius:13px;{knob}"></div>', f"background:{ACTION if on else SWITCH_OFF};border-radius:17px;")
    return tap(x, y, w, ROW_H, sb.stacked(words, pad=24, gap=2 if value else -4) + switch)


def choice_row(i, words, sub="", tick=False, y0=ROW_Y0):
    """One of a choice's options: its name, a line under it, the one in use ticked."""
    y, x, w = row_at(i, y0)
    lines = [(f"{words}{TICK if tick else ''}", BODY, "#fff")] + ([(sub, CAP, CAPTION)] if sub else [])
    return tap(x, y, w, ROW_H, sb.stacked(lines, pad=24))


def scroll_mark(first, shown, total):
    """Where a list is: a thin arc at 3 o'clock, the part shown brighter (Wear OS's scroll indicator, round)."""
    span = 40
    a0 = 90 - span / 2
    s0 = a0 + span * first / total
    s1 = a0 + span * (first + shown) / total
    return (f'<path d="{arc(R - 12, a0, a0 + span)}" stroke="#3a3a3e" stroke-width="6" fill="none" '
            f'stroke-linecap="round"/><path d="{arc(R - 12, s0, s1)}" stroke="#bdbdbd" stroke-width="6" '
            f'fill="none" stroke-linecap="round"/>')


def menu_title(words):
    return tc(64, words, CAP, CAPTION)


# ---- the strings drawn ------------------------------------------------------------------------------------------------
# An IPSC string of 24 shots: a draw, pairs, two reloads and moves between places; drawn, not recorded.
IPSC = [1.38, 1.61, 1.84, 2.06, 2.91, 3.14, 3.36, 3.58, 4.27, 4.51, 4.72, 4.95, 6.94, 7.20, 7.43, 7.66, 9.02,
        9.27, 9.49, 9.71, 16.10, 16.39, 16.61, 16.82]
PRS_STAGE = 90
PRS = [(7.4, True), (15.1, False), (22.8, True), (31.0, True), (39.6, True), (43.0, True), (58.3, False),
       (66.1, True), (81.4, True), (88.6, False), (91.2, None)]     # None: after the time


def mmss(s, tenths=False):
    m, s2 = divmod(s, 60)
    return f"{int(m)}:{s2:04.1f}" if tenths else f"{int(m)}:{int(round(s2)):02d}"


def splits(times):
    return [times[0]] + [round(b - a, 2) for a, b in zip(times, times[1:])]


# ---- IPSC ------------------------------------------------------------------------------------------------------------

def ipsc_ready():
    if sb.SKIN != "standard":
        return _ipsc_idle()
    inner = (tc(CAP_Y, "IPSC", CAP, CAPTION) + number("0.00", CAPTION) + tc(LINE_Y, "Ready, then Start", CAP, CAPTION) +
             pill("IPSC"))
    return device(inner, blue="Ready")


def ipsc_made_ready():
    """Blue once: nothing runs yet, the next press is the officer's Start."""
    if sb.SKIN != "standard":
        return _ipsc_ready()
    inner = (tc(CAP_Y, "IPSC", CAP, CAPTION) + middle("Ready") + tc(LINE_Y, "the beep 1 to 4 s after Start", CAP, CAPTION))
    return device(inner, yellow="Back", blue="Start")


# The battery shows where a run can start (Ready, a result); from Start to the run's end it is hidden: a run never
# stops for it, and the PRS ring takes the top.
def ipsc_standby():
    if sb.SKIN != "standard":
        return _ipsc_standby()
    inner = (tc(R - 40, "Standby", 64, lh=80) + tc(LINE_Y, f"the beep in 1 to 4 s{WORKING}", CAP, CAPTION))
    return device(inner, blue="Cancel", status="")


def ipsc_running(n=9):
    if sb.SKIN != "standard":
        return _ipsc_running(n)
    t = IPSC[:n]
    inner = (tc(CAP_Y, f"Listening{WORKING}", CAP, CAPTION) + number(f"{t[-1]:.2f}") +
             tc(LINE_Y, f"{n} shots · split {splits(t)[-1]:.2f}", BODY))
    return device(inner, blue="Stop", status="")


def ipsc_result():
    if sb.SKIN != "standard":
        return _ipsc_result()
    inner = (tc(CAP_Y, "String 3", CAP, CAPTION) + number(f"{IPSC[-1]:.2f}") +
             tc(LINE_Y, f"{len(IPSC)} shots · first {IPSC[0]:.2f}", BODY) + pill("IPSC"))
    return device(inner, yellow="Review", blue="Ready")


def shot_row(i, n, t, split, struck=False):
    y, x, w = row_at(i)
    deco = "text-decoration:line-through;color:#9a9a96;" if struck else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 26px;gap:18px;{deco}">'
             f'<span style="font-size:{CAP}px;color:{CAPTION};width:34px">{n}</span>'
             f'<span style="font-size:{BODY}px;flex:1">{t:.2f}</span>'
             f'<span style="font-size:{CAP}px;color:{CAPTION}">+{split:.2f}</span></div>')
    return tap(x, y, w, ROW_H, inner)


def ipsc_review():
    # shot 22 taken out (an echo): the row stays, struck, and shot 23's split runs from shot 21
    rows = (shot_row(0, 22, IPSC[21], round(IPSC[21] - IPSC[20], 2), struck=True) +
            shot_row(1, 23, IPSC[22], round(IPSC[22] - IPSC[20], 2)) +
            shot_row(2, 24, IPSC[23], round(IPSC[23] - IPSC[22], 2)))
    inner = menu_title(f"{len(IPSC) - 1} shots · {IPSC[-1]:.2f}") + rows
    return device(inner, yellow="Back", blue="Ready", status="", svg=scroll_mark(21, 3, 24))


def ipsc_shot():
    inner = (menu_title("Shot 24") + tc(112, f"{IPSC[-1]:.2f}", VALUE) + tc(172, "split 0.21", CAP, CAPTION) +
             tap(fit(228)[0], 228, fit(228)[1], ROW_H, centred("Not a shot", BODY, "#fff", "an echo, a neighbour"), GREY))
    return device(inner, yellow="Back", status="")


def ipsc_menu():
    inner = (menu_title("IPSC") + list_row(0, "Start", "Random, 1 to 4 s") + list_row(1, "Par", "Off") +
             list_row(2, "Microphone", "Unsuppressed"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 5))


def par_editor():
    inner = menu_title("Par") + stepper("2.5", "seconds, then one more beep")
    return device(inner, yellow="Back", blue="Done", status="")


def ipsc_start_choice():
    inner = (menu_title("Start") + choice_row(0, "Random", "1 to 4 s after Start", tick=True) +
             choice_row(1, "Fixed", "3 s after Start") + choice_row(2, "On the button", "for practice"))
    return device(inner, yellow="Back", status="")


B1_TITLE = "36.1 The face"
B2_TITLE = "36.2 The IPSC timer"
B3_TITLE = "36.3 The PRS timer"
B4_TITLE = "36.4 The beep and the microphone"
B5_TITLE = "36.5 Settings, and when things go wrong"
B0_TITLE = "36.0 The menu tree"

PROPOSAL = sb.tag("Proposal, not approved", 18) if False else (
    '<span style="display:inline-block;margin-left:14px;vertical-align:4px;background:#ffcf4d;color:#161616;'
    'border-radius:8px;padding:2px 10px;font-size:15px;font-weight:600">Proposal, not approved</span>')


def approved(t, sub):
    return title(t, sub)


def proposal(t, sub):
    return title(t + PROPOSAL, sub)


def cell(dev, name, words, w=600):
    return col(w, dev, f'<div class="h" style="margin-top:16px">{name}</div>', note(words, 6))


def B2():
    return (approved(B2_TITLE, "The range officer holds the timer behind the shooter. Blue makes ready, Blue again "
                               "starts on the officer's call; the beep comes after a random wait, every shot heard is timed; the last shot is the time. While the "
                               "shooter runs, the screen changes only when a shot is heard. Board 36.8 has every "
                               "state and what each button does in it.") +
            row(cell(ipsc_ready(), "Ready",
                     "Nothing timed yet. Blue makes ready. The timer's name opens what it can change."),
                cell(ipsc_made_ready(), "Made ready",
                     "Blue once: the timer waits for the officer, whatever the shooter needs. The next press is the "
                     "start, on the officer's call; under Ready, when the beep comes then. Back undoes it."), gap=80) +
            row(cell(ipsc_standby(), "Standby",
                     "The officer says Standby as the button is pressed (IPSC 8.3.3). The wait runs (dots, work under "
                     "way); blue cancels it, before the beep only. From Start to the run's end the battery is not "
                     "drawn: a run never stops for it."),
                cell(ipsc_running(), "The string",
                     "Each shot heard replaces the time: the latest shot, its count and its split. No running clock: "
                     "it would show a time nobody shot. Blue stops listening: in IPSC that is how every string "
                     "ends, so a press is enough."), gap=80) +
            row(cell(ipsc_result(), "The result",
                     "The last shot is the string's time (IPSC 9.2.1); the count says whether every round was heard, "
                     "the first shot is the draw. Yellow reviews, blue makes ready for the next string."),
                cell(ipsc_review(), "Review",
                     "Every shot with its split, newest last, opened at the end. Shot 22 was an echo, taken out: its "
                     "row stays, struck, and 23's split runs from 21. A row opens the shot, in every timer. Blue still "
                     "makes ready for the next string."), gap=80) +
            row(cell(ipsc_shot(), "A shot",
                     "Not a shot takes an echo or a neighbour's shot out of the string, and the time with it; on a "
                     "shot taken out the same row reads Put back. Nothing asks: it can be undone."),
                cell(ipsc_menu(), "The menu",
                     "What this timer can change, and which timer this is (board 36.5). Three "
                     "rows a screen, whole rows, the list snaps to them (the unit's rules); the arc at 3 o'clock "
                     "says there is more: Timer and Settings. A row that leaves fades out past the first or the last "
                     "place, so nothing cuts it."), gap=80) +
            row(cell(ipsc_start_choice(), "A choice",
                     "A full screen of whole rows, the one in use ticked; a tap picks and goes back. Fixed and On the "
                     "button are for practice: a match is random, 1 to 4 s (IPSC 8.3.3)."),
                cell(par_editor(), "Par, for practice",
                     "One more beep, so many seconds after the start's: a draw or a string to beat. Steps of 0.1 s, a "
                     "held sign faster; below half a second it is Off. While one is set, Ready says so beside the "
                     "timer's name."), gap=80))


# ---- PRS -------------------------------------------------------------------------------------------------------------

def time_ring(left, total, colour="#fff"):
    frac = max(0.0, min(1.0, left / total))
    back = (f'<circle cx="{R}" cy="{R}" r="{RING_R}" stroke="#2c2c30" stroke-width="14" fill="none"/>')
    if frac <= 0:
        return back
    end = 360 * frac
    path = (f'<circle cx="{R}" cy="{R}" r="{RING_R}" stroke="{colour}" stroke-width="14" fill="none"/>' if frac >= 1
            else f'<path d="{arc(RING_R, 0, end)}" stroke="{colour}" stroke-width="14" fill="none" '
                 f'stroke-linecap="round"/>')
    return back + path


def prs_counts(at):
    shots = [p for p in PRS if p[0] <= at and p[1] is not None]
    return len(shots), sum(1 for p in shots if p[1])


def prs_ready():
    if sb.SKIN != "standard":
        return _prs_ready()
    inner = (tc(CAP_Y, "Stage time", CAP, CAPTION) + number(mmss(PRS_STAGE)) +
             tc(LINE_Y, "warns at 30 s and 10 s left", CAP, CAPTION) + pill("PRS"))
    return device(inner, blue="Ready")


def prs_made_ready():
    if sb.SKIN != "standard":
        return _prs_made_ready()
    inner = (tc(CAP_Y, "Ready", CAP, CAPTION) + number(mmss(PRS_STAGE)) +
             tc(LINE_Y, "the beep 1 to 3 s after Start", CAP, CAPTION))
    return device(inner, yellow="Back", blue="Start")


HOLD_STOP = "Hold to stop"      # where a run ends by itself (PRS, the companion), blue stops it only on a 1 s hold


def prs_running(at=43.0):
    if sb.SKIN != "standard":
        return _prs_running(at)
    left = PRS_STAGE - at
    n, h = prs_counts(at)
    inner = (tc(CAP_Y, "time left", CAP, CAPTION) + number(mmss(left)) +
             tc(LINE_Y, f"{n} shots · {h} hits", BODY))
    return device(inner, yellow="Hit", blue=HOLD_STOP, status="", svg=time_ring(left, PRS_STAGE))


def prs_last(at=82.0):
    if sb.SKIN != "standard":
        return _prs_last(at)
    left = PRS_STAGE - at
    n, h = prs_counts(at)
    # the tag behind the figures, which stay where every face has them, centred on their ink as drawn (measured:
    # the figures' ink runs 182 to 282 px down the screen); the ring stays white: amber beside the yellow button's Hit
    # would read as the button
    back = box(R - 150, 232 - 64, 300, 128, "", f"background:{TAG_BG};border-radius:26px")
    inner = (tc(CAP_Y, "time left", CAP, CAPTION) + back + number(mmss(left)) +
             tc(LINE_Y, f"{n} shots · {h} hits", BODY))
    return device(inner, yellow="Hit", blue=HOLD_STOP, status="", svg=time_ring(left, PRS_STAGE))


def prs_time():
    if sb.SKIN != "standard":
        return _prs_time()
    n, h = prs_counts(PRS_STAGE)
    last = [p for p in PRS if p[1] is not None][-1][0]
    top = (f'<div style="position:absolute;left:0;top:{CAP_Y - 10}px;width:{D}px;display:flex;justify-content:center;'
           f'align-items:center;gap:14px"><span style="font-size:{CAP}px;color:{CAPTION}">Time</span>'
           f'{tag("1 late")}</div>')
    inner = (top + number(str(h)) + tc(LINE_Y, f"hits of {n} · last {mmss(last, True)}", BODY) + pill("PRS"))
    return device(inner, yellow="Review", blue="Ready")


def prs_shot_row(i, n, t, hit):
    """A shot in review: its time and its call, in words; a row opens the shot, as in every timer."""
    y, x, w = row_at(i)
    call = "late" if hit is None else "Hit" if hit else "Miss"
    colour = CAPTION if hit is None else "#fff"
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 26px;gap:16px">'
             f'<span style="font-size:{CAP}px;color:{CAPTION};width:34px">{n}</span>'
             f'<span style="font-size:{BODY}px;flex:1">{mmss(t, True)}</span>'
             f'<span style="font-size:{BODY}px;color:{colour}">{call}</span></div>')
    return tap(x, y, w, ROW_H, inner)


def prs_review():
    rows = "".join(prs_shot_row(i, n + 1, *PRS[n]) for i, n in enumerate(range(8, 11)))
    n, h = prs_counts(PRS_STAGE)
    inner = menu_title(f"{h} hits of {n}") + rows
    return device(inner, yellow="Back", blue="Ready", status="", svg=scroll_mark(8, 3, 11))


def prs_shot():
    """A PRS shot: its call is a choice of two, the one called ticked; Not a shot takes it out, as in IPSC."""
    inner = (menu_title(f"Shot 10 · {mmss(PRS[9][0], True)}") + choice_row(0, "Hit") +
             choice_row(1, "Miss", tick=True) + list_row(2, "Not a shot"))
    return device(inner, yellow="Back", status="")


def stepper(value, unit_words=""):
    """The unit's number editor, round: the value big on top, minus and plus side by side under it."""
    minus = tap(R - 130, 214, 120, 104, centred("−", 56))
    plus = tap(R + 10, 214, 120, 104, centred("+", 56))
    return tc(104, value, 84, lh=100) + minus + plus + (tc(334, unit_words, CAP, CAPTION) if unit_words else "")


def prs_time_editor():
    inner = menu_title("Stage time") + stepper("1:30", "in steps of 5 s")
    return device(inner, yellow="Back", blue="Done", status="")


def prs_menu():
    inner = (menu_title("PRS") + list_row(0, "Stage time", "1:30") + list_row(1, "Start", "Random, 1 to 3 s") +
             list_row(2, "Warnings", "30 s and 10 s left"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 6))


def B3():
    return (approved(B3_TITLE, "A PRS stage runs against a stage time. The timer counts down where the shooter can "
                               "see it (on the barricade by its magnet, or in the officer's hand), warns before the "
                               "end, and calls the time with a long beep. Yellow marks a hit as the spotter calls it. "
                               "Board 36.8 has every state and what each button does in it.") +
            row(cell(prs_ready(), "Ready",
                     "The stage time, big: the number every PRS stage brief gives. Blue makes ready."),
                cell(prs_made_ready(), "Made ready",
                     "Blue once, as in IPSC; the officer says Stand by as blue is pressed again, and the beep follows "
                     "in 1 to 3 s (PRS 3.3.6). Back undoes it."), gap=80) +
            row(cell(prs_running(), "The stage",
                     "The ring is the time left, emptying clockwise: read from the corner of the eye, without the "
                     "figures. Yellow marks the latest shot a hit. Blue stops only on a hold of 1 s: it is the twin "
                     "of the button pressed on every call, and the stage ends by itself at Time."),
                cell(prs_last(), "The last 10 s",
                     "Look here: the figures in the filled tag, with the beep's warning. The ring stays white: amber "
                     "beside the yellow button's Hit would read as the button. The 30 s warning is the beep alone."), gap=80) +
            row(cell(prs_time(), "Time",
                     "The long beep, then the hits, the shots and the last shot's time, the tie-break (PRS 3.7.1). "
                     "A shot up to 0.3 s past the time counts (3.3.11); a later one is kept but said apart: Time, "
                     "plain, and the tag for what to look at."),
                cell(prs_review(), "Review",
                     "Each shot with its time and its call, in words; late marks a shot after the time. A row opens "
                     "the shot, as in IPSC."), gap=80) +
            row(cell(prs_shot(), "A shot",
                     "The call is a choice of two, the one called ticked; a tap changes it. The spotter sees the last "
                     "impact after the long beep, so that call is put in here. Not a shot takes it out, as in IPSC. "
                     "Nothing asks: it can be undone."),
                cell(prs_time_editor(), "The stage time",
                     "The unit's number editor, round: big value, minus and plus of 100 px, a hold repeats; under "
                     "it, its step. Blue keeps it; Back leaves it as it was, as on the unit."), gap=80) +
            row(cell(prs_menu(), "The menu",
                     "The same menu as IPSC's, with the PRS timer's own rows; then Microphone, Timer and Settings. The "
                     "warnings: 30 s and 10 s, 10 s, or none."),
                col(600, head("HIT, AND A SHOT NOT HEARD"),
                    note("Yellow marks the latest shot that is not yet a hit. With none waiting, it adds a shot the "
                         "timer did not hear and marks it: the spotter's call is the record, the microphone only "
                         "helps."),
                    note("A press is felt (a short buzz) and the count changes on the screen beside the time, so the "
                         "officer sees it took without looking for it.")), gap=80))


# ---- the beep and the microphone ------------------------------------------------------------------------------------
# The speaker's level by frequency as the timer's own microphone hears it, measured on a StopWatch (2026-12-22), less
# what an earmuff takes (28 dB at 1 kHz, 5 more an octave): under its loudest, dB
SWEEP = [(1.01, -4.0), (1.12, -2.8), (1.23, -2.5), (1.35, -4.2), (1.49, -2.9), (1.64, -1.6), (1.81, -0.3), (1.9, 0),
         (1.99, 0), (2.19, -3.7), (2.42, -6.4), (2.66, -6.1), (2.93, -6.8), (3.23, -7.5), (3.55, -11.2), (3.91, -13.9),
         (4.2, -16), (5.0, -16)]
PX0, PX1, PY0, PY1 = 96, 370, 136, 300          # the plot's box on the screen


def sweep_plot(upto=None, pick=None):
    pts = [(PX0 + (f - 1.0) / 4.0 * (PX1 - PX0), PY0 + (-db) / 16 * (PY1 - PY0)) for f, db in SWEEP
           if upto is None or f <= upto]
    line = " ".join(f"{x:.0f},{y:.0f}" for x, y in pts)
    base = f'<path d="M{PX0} {PY1} L{PX1} {PY1}" stroke="#55555a" stroke-width="2"/>'
    curve = f'<polyline points="{line}" fill="none" stroke="#fff" stroke-width="5" stroke-linejoin="round"/>'
    mark = ""
    if pick:
        x = PX0 + (pick - 1.0) / 4.0 * (PX1 - PX0)
        mark = (f'<path d="M{x:.0f} {PY0 - 6} L{x:.0f} {PY1}" stroke="{ORANGE}" stroke-width="3" '
                f'stroke-dasharray="6 6"/><circle cx="{x:.0f}" cy="{PY0}" r="9" fill="{ORANGE}"/>')
    return base + curve + mark


def axis_words():
    """The plot's ends named: what the line runs from and to."""
    return (tc(PY1 + 8, "1 kHz", CAP, CAPTION, x=PX0 - 60, w=120) + tc(PY1 + 8, "5 kHz", CAP, CAPTION, x=PX1 - 60,
                                                                        w=120))


def sound_page():
    inner = (menu_title("Sound") + list_row(0, "Tone", "1.9 kHz, found") + list_row(1, "Loudness", "Full") +
             list_row(2, "Test the beep"))
    return device(inner, yellow="Back", status="")


def finding():
    inner = tc(66, f"Finding the tone{WORKING}", CAP, CAPTION) + axis_words()
    return device(inner, blue="Cancel", status="", svg=sweep_plot(upto=3.1))


def found():
    inner = (menu_title("Found") + axis_words() + tc(344, "1.9 kHz", BODY) +
             tc(384, "the loudest through muffs", CAP, CAPTION))
    return device(inner, yellow="Back", blue="Use it", status="", svg=sweep_plot(pick=1.9))


# The bar of what the microphone hears, one look wherever it is drawn: white, what counts (a shot here, the officer's
# beep); grey, what must not count (the other bays, far beeps); orange, the line between them; the fill, the level now.
MX0, MX1, MY, MH = 103, 363, 120, 40


def meter(level, grey=(), white=(), mark=0.66, y=MY, names=()):
    """names: (where on the bar, words, colour), drawn under it: what each mark is."""
    def at(p):
        return MX0 + (MX1 - MX0) * p
    fill = at(level)
    marks = "".join(f'<path d="M{at(p):.0f} {y - 8} L{at(p):.0f} {y + MH + 8}" stroke="{CAPTION}" stroke-width="4"/>'
                    for p in grey)
    marks += "".join(f'<path d="M{at(p):.0f} {y - 12} L{at(p):.0f} {y + MH + 12}" stroke="#fff" stroke-width="6"/>'
                     for p in white)
    m = at(mark)
    svg = (f'<rect x="{MX0}" y="{y}" width="{MX1 - MX0}" height="{MH}" rx="10" fill="#2c2c30"/>'
           f'<rect x="{MX0}" y="{y}" width="{max(0, fill - MX0):.0f}" height="{MH}" rx="10" fill="#8a8a8e"/>{marks}'
           f'<path d="M{m:.0f} {y - 12} L{m:.0f} {y + MH + 12}" stroke="{ORANGE}" stroke-width="5"/>')
    words = "".join(tc(y + MH + 14, w, CAP, c, x=round(at(p)) - 40, w=80) for p, w, c in names)
    return svg, words


# The Microphone page's bar is to scale: -60 dBFS at its left end, 0 at its right. Measured on the StopWatch with its
# microphone's gain put right (progress.md, 2026-12-22): a quiet room -55, a firm press of a button -16 to -18, a loud
# clap at 30 cm -10 to -12. Each gun's line: the first is built and proven by hand, the other two are set at a range.
GUNS = [("Unsuppressed", "but not a .22 rifle", -12), ("Suppressed", "or a .22 rifle", -20),
        ("Suppressed .22", "a quiet range only", -32)]


def on_bar(db):
    return 1 + db / 60


def step_row(y, value):
    """The line by hand: a sign either side of its number, each a target of its own."""
    x, w = fit(y)
    side = 96
    sign = lambda left, words: tap(left, y, side, ROW_H, centred(words, 56))                              # noqa: E731
    return (sign(x, "&minus;") + sign(x + w - side, "+") + tc(y + 14, "line", CAP, CAPTION) + tc(y + 42, value, BODY))


def db_words(db):
    return f"&minus;{-db} dB"


def microphone_page(gun=0, level=-55, heard=None, words="", line=None, down=False):
    """heard: the last sound's level; white and counted over the line, grey under it. words: what became of it. line: set by
    hand, not the gun's own. down: the list drawn one row on."""
    name, _, own = GUNS[gun]
    line = own if line is None else line
    counted = heard is not None and heard >= line
    svg, _ = meter(on_bar(level), grey=[on_bar(heard)] if heard is not None and not counted else (),
                   white=[on_bar(heard)] if counted else (), mark=on_bar(line), y=118)
    if down:
        inner = (menu_title("Microphone") + step_row(ROW_Y0, db_words(line)) + list_row(1, "Gun", name) +
                 list_row(2, "Shots at least", "0.05 s apart"))
        return device(inner, yellow="Back", status="", svg=scroll_mark(1, 3, 4))
    words = words or (f"the gun's own is {db_words(own)}" if line != own else "a shot goes over the line")
    inner = (menu_title("Microphone") + tc(168, words, CAP, "#fff" if counted else CAPTION) +
             step_row(208, db_words(line)) + list_row(2, "Gun", name))
    return device(inner, yellow="Back", status="", svg=svg + scroll_mark(0, 3, 4))


def apart_choice():
    inner = (menu_title("Shots at least") + choice_row(0, "0.05 s apart", "tells every pair apart", tick=True) +
             choice_row(1, "0.08 s apart") + choice_row(2, "0.12 s apart"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 4))


def gun_choice(gun=0):
    inner = menu_title("Gun") + "".join(choice_row(i, n, d, tick=i == gun) for i, (n, d, _) in enumerate(GUNS))
    return device(inner, yellow="Back", status="")


def range_listen():
    svg, words = meter(0.31, grey=[0.48], names=[(0.48, "bays", CAPTION)])
    inner = (menu_title("From the range") + words + tc(232, f"Listening to the bays{WORKING}", BODY) +
             tc(280, "keep this bay quiet, 10 s", CAP, CAPTION))
    return device(inner, blue="Cancel", status="", svg=svg)


def range_shot():
    svg, words = meter(0.0, grey=[0.48], white=[0.86], names=[(0.42, "bays", CAPTION), (0.66, "line", ORANGE),
                                                              (0.90, "here", "#fff")])
    inner = menu_title("From the range") + words + tc(232, "Now one shot, here", BODY)
    return device(inner, yellow="Back", blue="Keep", status="", svg=svg)


def cannot_tell():
    svg, words = meter(0.0, grey=[0.84], white=[0.88], names=[(0.66, "line", ORANGE), (0.86, "both", "#fff")])
    inner = (menu_title("From the range") + words + f'<div style="position:absolute;left:0;top:226px;width:{D}px;'
             f'text-align:center">{tag("Can&#39;t tell them apart")}</div>' +
             tc(282, "the bays are as loud as a shot here", CAP, CAPTION) +
             tc(314, "hold it nearer the shooter, within 2 m", CAP, CAPTION))
    return device(inner, yellow="Back", blue="Again", status="", svg=svg)


def B4():
    return (approved(B4_TITLE, "A timer is its beep and its ear. The beep goes out at the tone this speaker is "
                               "loudest at through earmuffs, found by the timer itself; the microphone is set to hear "
                               "this bay's shots and not the next bay's, from the range itself. The speaker is small: "
                               "its parts' data give about 87 to 90 dB at 30 cm, against 105 to 110 dB for a dedicated "
                               "timer, so it is measured before anything is built.") +
            row(cell(sound_page(), "Sound",
                     "The beep's tone, found, not typed: its row runs the finder. The loudness (Full, or Half "
                     "indoors). Test the beep sounds it once."),
                cell(finding(), "Finding the loudest tone",
                     "The speaker sweeps 1 to 5 kHz and the timer's own microphone measures it, about 5 s. A tiny "
                     "speaker is loud only near its resonance; passive muffs cut 4 kHz some 10 dB more than 1 kHz. "
                     "So the curve is the speaker's, weighed by a muff's: what reaches a covered ear."),
                gap=80) +
            row(cell(found(), "Found",
                     "The peak through muffs, found on this unit. Blue uses it; Back keeps the tone there was. "
                     "The curve is one StopWatch's, measured (2026-12-22): 1.9 kHz, some 6 dB louder at a covered ear than "
                     "the 2.7 kHz it starts with. When the sweep is hardly heard, it says so and keeps the tone."),
                cell(microphone_page(), "Microphone",
                     "In each timer's menu, for it goes with the gun of the day. What the microphone hears, live, and "
                     "the line a shot must reach. The gun sets the line; minus and plus move it by 1 dB, held they run, "
                     "and it moves on the bar at once: the next shot says whether it is right. Each gun keeps its own."), gap=80) +
            row(cell(gun_choice(), "Which gun",
                     "Three lines, by how loud the gun is where the timer is held. A .22 rifle and a suppressed "
                     "centrefire rifle reach it about as loud (125 and 123 dB a metre behind the shooter), so they "
                     "share one. A suppressed .22 is the quietest, 100 to 105 dB: at its line voices and knocks near "
                     "the timer may count too."),
                cell(microphone_page(level=-30, heard=-9, words="Counts as a shot"), "Loud enough",
                     "Any sound over the line leaves a white mark and says so, for 2 s: one clap or one shot shows "
                     "whether the timer hears this gun, before a string depends on it."), gap=80) +
            row(cell(microphone_page(level=-34, heard=-17, words="Too quiet"), "Too quiet",
                     "A sound under the line leaves a grey mark. Here a press of the timer's own button, drawn where "
                     "it was measured: under the line for unsuppressed guns, over the other two."),
                cell(microphone_page(gun=1, level=-34, heard=-17, words="Counts as a shot"), "The quieter lines",
                     "On these two, or on a line set lower by hand, the same press would reach the line, drawn here as any sound that loud. So a sound "
                     "at the very moment of a press counts only when it reaches the first line: a press of Hit is "
                     "never a shot. The first line needs no such rule."), gap=80) +
            row(cell(microphone_page(line=-15), "Set by hand",
                     "Three taps on minus: quieter sounds count now. While the line is not the gun's own, the page says "
                     "what that was, so it can be found again."),
                cell(microphone_page(down=True), "Two shots, or a shot and its echo",
                     "The last row, one scroll down: a sound sooner after a shot than this is its echo and is not "
                     "counted. 0.05 s, the least the timer can tell apart, until a wall or a berm answers."), gap=80) +
            row(cell(apart_choice(), "How far apart",
                     "0.05, 0.08, 0.12 or 0.25 s. The longest is for echoes off walls, where nobody shoots pairs."),
                gap=80) +
            row(cell(range_listen(), "Set from the range: the bays",
                     "First the range around: 10 s of the other bays' shots, this bay quiet. The loudest is what the "
                     "timer must not count. The bar is the same everywhere: white counts, grey must not, orange is "
                     "the line; the marks are named under it, so no words explain them."),
                cell(range_shot(), "Set from the range: one shot here",
                     "Then one shot from this bay's place. The line goes between the two: blue keeps it. Indoors, on "
                     "a suppressed rifle or a .22 the gap is smaller, and the screen says so."), gap=80) +
            row(cell(cannot_tell(), "Can't tell them apart",
                     "Every shot near the timer is louder than its microphone can hear (a MEMS microphone clips near "
                     "120 dB; a shot a metre away peaks near 150 to 165), so the bays may reach it as loud as this "
                     "bay. Then it says so, and what helps: the makers' own advice, within 2 m."),
                col(600, head("THE BEEP AND THE SHOTS, ONE CLOCK"),
                    note("The beep is played and the microphone read through the same codec, on one sample clock: a "
                         "shot is timed in samples from the beep's first sample, so no task's delay enters a time. "
                         "While the timer beeps only a sound louder than the beep counts, so its own beep is never a shot."),
                    note("The gun sets the line; From the range sets it for this place instead, and Gun then says so. "
                         "By hand it is set on the Microphone page.")), gap=80))


# ---- settings and the edges -------------------------------------------------------------------------------------------

def settings_page():
    inner = (menu_title("Settings") + list_row(0, "Sound") + list_row(1, "Screen") +
             list_row(2, "Wi-Fi"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 5))


def screen_page():
    inner = menu_title("Screen") + list_row(0, "Skin", "Claude") + list_row(1, "Brightness", "80%")
    return device(inner, yellow="Back", status="")


def skin_choice():
    inner = (menu_title("Skin") + choice_row(0, "Standard", "the timer restarts") + choice_row(1, "Claude", tick=True) +
             choice_row(2, "DeepSeek", "the timer restarts"))
    return device(inner, yellow="Back", status="")


def off_after():
    inner = (menu_title("Off after") + choice_row(0, "10 min", "on battery") +
             choice_row(1, "30 min", "on battery", tick=True) + choice_row(2, "Never"))
    return device(inner, yellow="Back", status="")


def version_page():
    inner = (menu_title("Version") + tc(104, "owmc-timer-7654321", CAP, CAPTION) + tc(142, "v1.5.0", BODY) +
             action_row(1, "Install", "v1.6.0") + tc(320, "about a minute, then a restart", CAP, CAPTION))
    return device(inner, yellow="Back", status="")


def station_page():
    icon = (f'<div style="display:flex;justify-content:center;align-items:center;gap:12px">'
            f'{sb.link_line("Linked", "quiet")}</div>')
    inner = (menu_title("Station") + f'<div style="position:absolute;left:0;top:100px;width:{D}px">{icon}</div>' +
             tc(150, "each string sent as it ends", CAP, CAPTION) +
             tap(fit(200)[0], 200, fit(200)[1], ROW_H, centred("Forget the station", BODY), DANGER))
    return device(inner, yellow="Back", status="")


def timer_choice(companion=False):
    """companion: with ADR-037's third timer."""
    inner = (menu_title("Timer") + choice_row(0, "IPSC", "the officer's", tick=not companion) +
             choice_row(1, "PRS", "the officer's, a stage time") +
             (choice_row(2, "Companion", "yours, on their beep", tick=True) if companion else ""))
    return device(inner, yellow="Back", status="")


def none_heard():
    if sb.SKIN != "standard":
        return _none_heard()
    inner = (tc(CAP_Y, "String 4", CAP, CAPTION) +
             f'<div style="position:absolute;left:0;top:{R - 34}px;width:{D}px;text-align:center">'
             f'{tag("No shots heard", VALUE)}</div>' + pill("IPSC"))
    return device(inner, yellow="Microphone", blue="Ready")


def kept():
    if sb.SKIN != "standard":
        return _kept()
    inner = (tc(CAP_Y, "String 3, kept", CAP, CAPTION) + number("8.41") +
             tc(LINE_Y, "12 shots, then a restart", BODY) + pill("IPSC"))
    return device(inner, yellow="Review", blue="Ready")


def power_menu():
    """The red button held 1 s, over any screen: the rifle unit's menu, its Cancel here the yellow button's Back."""
    inner = menu_title("Power") + action_row(0, "Reboot") + list_row(1, "Power off", bg=DANGER)
    return device(inner, yellow="Back", status="")


def low_battery():
    if sb.SKIN != "standard":
        return _low_battery()
    inner = (tc(CAP_Y, "String 3", CAP, CAPTION) + number(f"{IPSC[-1]:.2f}") +
             tc(LINE_Y, f"{len(IPSC)} shots · first {IPSC[0]:.2f}", BODY) + pill("IPSC"))
    top = f'<div style="position:absolute;left:0;top:18px;width:{D}px;text-align:center">{tag("9%", BODY)}</div>'
    return device(inner + top, yellow="Review", blue="Ready", status="")


def B5():
    return (approved(B5_TITLE, "Settings are few: the timer is a timer. And the times it would be wrong to trust "
                               "it, drawn so they are seen.") +
            row(cell(settings_page(), "Settings",
                     "Sound, Screen, Wi-Fi, Power and Version: the timer's own, under the menu of every timer. A "
                     "newer firmware is a first row of its own (36.11); nothing pops up."),
                cell(timer_choice(), "Timer",
                     "Which timer this is, the one in use ticked, from the Timer row of every timer's menu. A tap "
                     "picks and goes back; that timer's Ready comes up."),
                gap=80) +
            row(cell(screen_page(), "Screen",
                     "The skin and the brightness, 10 to 100% by tens, seen as it is set. The screen goes dark by itself "
                     "after 5 minutes in Ready with nothing done, never in a run."),
                cell(skin_choice(), "The skin",
                     "A girl is offered when her face is in the timer. A choice restarts it, which reads her face."), gap=80) +
            row(cell(off_after(), "Power: off after",
                     "On its battery, in Ready, nothing done for so long: it says Going off for 2 s, and a press keeps it "
                     "on. On USB it stays on. An empty battery does the same, between strings only."),
                cell(version_page(), "Version, and the update",
                     "The timer's name and its firmware. The row checks for an update, installs the one found, with its "
                     "percent, then restarts; a firmware that fails falls back by itself, as the unit's (ADR-029)."),
                gap=80) +
            row(col(1280, head("THE BUTTONS"),
                    note("Blue moves the run on, and is the one pressed without looking: Ready, Start, Stop, and at a "
                         "routine's end Done, Keep, Use it. Yellow is the screen's other button: Back, Review, Hit, or "
                         "the way to what would help (Microphone, when no shot was heard)."),
                    note("Where the time ends a run by itself (PRS), blue stops it only on a hold of 1 s. A button with "
                         "nothing written beside it does nothing on that screen. Board 36.8 draws every state with its "
                         "buttons."))) +
            row(cell(none_heard(), "No shots heard",
                     "Stopped with nothing heard: no time is drawn, and the tag says why in its place. Yellow goes "
                     "straight to Microphone, where the bar shows what it does hear."),
                cell(kept(), "Kept across a restart",
                     "A string is saved shot by shot, so a restart or a power-off in the middle of one loses nothing; the "
                     "screen says it was kept."), gap=80) +
            row(cell(low_battery(), "Low battery",
                     "The battery's place at the top becomes a tag under 10%. A string never stops for it; the "
                     "timer switches off only between strings."),
                cell(power_menu(), "The red button",
                     "As the rifle unit's power button: a press turns the timer on, and wakes a screen gone dark (5 "
                     "minutes in Ready with nothing done; any touch or button wakes it, and does only that); "
                     "held about 1 s it opens this menu, over any screen, a run going on under it. It asks nothing "
                     "more. Two quick presses switch off without the firmware, for a timer that has stopped; a hold "
                     "of 4 s is the chip's download mode (a dark screen, the green light flashing)."), gap=80))


# ---- the face ---------------------------------------------------------------------------------------------------------

def zones():
    """The screen's parts: the rim beside each button, the top, the middle, the foot."""
    keep = (f'<circle cx="{R}" cy="{R}" r="{HINT_R - 14}" fill="none" stroke="#5c5c60" stroke-width="2" '
            f'stroke-dasharray="8 8"/>')
    inner = (ipsc_result_inner())
    return device(inner, yellow="Review", blue="Ready", svg=keep)


def ipsc_result_inner():
    return (tc(CAP_Y, "String 3", CAP, CAPTION) + number(f"{IPSC[-1]:.2f}") +
            tc(LINE_Y, f"{len(IPSC)} shots · first {IPSC[0]:.2f}", BODY) + pill("IPSC"))


def B1():
    sizes = [["A pixel", "0.095 mm", "1.75 in across, 466 px: 266 ppi"],
             ["A touch target", "at least 96 px", "9.1 mm, above the station's 8.3 mm; rows 300 x 96, so three "
                                                  "whole rows fit the round"],
             ["Captions", "24 px", "2.3 mm: 10' and more at 40 cm"],
             ["Words acted on or warned by", "32 px", "3.0 mm: 16' at 40 cm, the station's rule"],
             ["Every timer's number", "140 px", "13 mm: 22' at 1.5 m, from the rifle; its figures centred on the "
                                                "screen's centre, on every face"]]
    return (approved(B1_TITLE, "The M5Stack StopWatch: a 52 mm round case, a 1.75 inch AMOLED with touch, a yellow "
                               "and a blue button on its upper rim, the red power button low on the left, a speaker "
                               "and a microphone behind, a magnet in the back. Drawn at the screen's real pixels.") +
            row(cell(zones(), "One face for every timer",
                     "The top: the battery, where a run can start (hidden while one runs). The middle: the one "
                     "number that matters, at one size on every timer, its figures centred on the screen's centre "
                     "(before there is one, a word in its place); a caption over it, one line under it. The foot: "
                     "the timer's name, the way into its menu. Beside each button, on the rim, its job now, in an "
                     "arc of the button's colour; inside the dashed circle, everything else."),
                col(600, head("WHY BUTTONS FIRST"),
                    note("A timer is worked without looking: the officer's eyes are on the shooter, the hands may be "
                         "gloved or wet. So everything a run needs is on the two buttons, and the screen says what "
                         "each does now, beside it. Touch is for what is done standing still: the review, the menu."),
                    '<div style="height:18px"></div>', head("SIZES"),
                    table(["", "", ""], sizes, width=600, widths=[200, 130, 270]),
                    '<div style="height:18px"></div>', head("THE LOOK"),
                    note("Black, light words, as the unit's AMOLED. One look for each state, as the unit and the "
                         "station: a tick for what is chosen, the filled tag for look here (the station's, on black), "
                         "orange for a screen's one main action (Install, Restart, Reboot) and a switch that is on, red "
                         "for what asks first, dots for work under way, dark grey for whatever a finger is on. Her skins "
                         "have a colour of their own for each. The buttons' own colours are only in the "
                         "arcs beside the buttons; no other yellow or blue line is drawn, so an arc is always a "
                         "button's."),
                    note("The type is the station's IBM Plex Sans Condensed: its figures are tabular, so a time "
                         "does not jump as it changes, and I, l, 1 and 0, O are told apart.")), gap=80))


# ---- the companion: the shooter's own StopWatch, started by the officer's beep ----------------------------------------
B6_TITLE = "36.6 The companion: started by the officer's beep"
B7_TITLE = "36.7 The unit, started by the companion"
UNIT_NAME = "HUD-1234567"                # placeholders, as the station's boards use
SW_NAME = "Timer-7654321"


def companion_idle():
    if sb.SKIN != "standard":
        return _companion_idle()
    inner = (tc(CAP_Y, "The rifle's stage time", CAP, CAPTION) + number("1:30") +
             tc(LINE_Y, f"linked: {UNIT_NAME}", CAP, CAPTION) + pill("Companion"))
    return device(inner, blue="Arm")


def companion_armed():
    if sb.SKIN != "standard":
        return _companion_armed()
    inner = (tc(CAP_Y, f"Listening for the beep{WORKING}", CAP, CAPTION) + number("1:30") +
             tc(LINE_Y, "2 far beeps passed by", CAP, CAPTION) + pill("Companion"))
    return device(inner, yellow="Disarm", blue="Start")


def companion_running(at=38.0):
    if sb.SKIN != "standard":
        return _companion_running(at)
    left = PRS_STAGE - at
    n = sum(1 for t, h in PRS if t <= at and h is not None)
    inner = (tc(CAP_Y, "the beep heard", CAP, CAPTION) + number(mmss(left)) + tc(LINE_Y, f"{n} shots", BODY))
    return device(inner, blue=HOLD_STOP, status="", svg=time_ring(left, PRS_STAGE))


def companion_time():
    if sb.SKIN != "standard":
        return _companion_time()
    shots = [t for t, h in PRS if h is not None]
    inner = (tc(CAP_Y, "Time · seconds to spare", CAP, CAPTION) + number(f"{PRS_STAGE - shots[-1]:.1f}") +
             tc(LINE_Y, f"{len(shots)} shots · the last {mmss(shots[-1], True)}", BODY) + pill("Companion"))
    return device(inner, yellow="Review", blue="Arm")


def companion_menu():
    inner = (menu_title("Companion") + list_row(0, "The officer's beep", "1.5 kHz, learned") +
             list_row(1, "Your rifle's unit", UNIT_NAME) + list_row(2, "Timer", "Companion"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 4))


def learn_beep():
    svg, words = meter(0.0, grey=[0.42], white=[0.9], mark=0.62,
                       names=[(0.40, "far", CAPTION), (0.64, "line", ORANGE), (0.92, "beep", "#fff")])
    inner = menu_title("The officer's beep") + words + tc(232, "Heard: 1.5 kHz", BODY)
    return device(inner, yellow="Back", blue="Keep", status="", svg=svg)


def pick_unit():
    inner = (menu_title("Your rifle's unit") + choice_row(0, UNIT_NAME, "the nearest", tick=True) +
             choice_row(1, "HUD-2345678", "farther") + choice_row(2, "HUD-3456789", "farther still"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 4))


def linking():
    if sb.SKIN != "standard":
        return _linking()
    inner = (menu_title("Linking") + tc(120, "this timer", CAP, CAPTION) + tc(150, SW_NAME, BODY) +
             tc(222, f"Asking HUD-2345678{WORKING}", BODY) + tc(270, "answer on the unit", CAP, CAPTION))
    return device(inner, yellow="Cancel", status="")


def B6():
    return (proposal(B6_TITLE, "For ADR-037. The shooter's own StopWatch, on the bag or the barricade by its magnet. It listens for "
                               "the officer's beep, whatever timer the officer uses, starts the rifle's unit on it and "
                               "keeps the shooter's own shots. The officer's timer stays the official one. Board 36.9 "
                               "has every state, the link's included.") +
            row(cell(companion_idle(), "Companion, between stages",
                     "A third timer, beside IPSC and PRS. Its stage time is the rifle's. The unit and the StopWatch "
                     "share one armed state: arming on either arms both, so the shooter's hands stay where they are "
                     "now (a tap on the unit's preset)."),
                cell(companion_armed(), "Armed: listening",
                     "It waits for the learned beep, as loud as the officer's beside the shooter; a beep from "
                     "another bay is quieter, and passes by, counted so it is seen. Blue starts both by hand; "
                     "yellow disarms both."),
                gap=80) +
            row(cell(companion_running(), "Heard: the stage runs",
                     "The beep starts this countdown and the unit's together, back-dated by the moment it took to "
                     "know the beep. Nothing to press while shooting; its own shots are counted. Blue stops only on "
                     "a hold of 1 s: the time ends the stage by itself."),
                cell(companion_time(), "Time",
                     "The time to spare, big: the pace the shooter learns from; under it the shots and the last "
                     "shot's time from the beep. Review has every shot and split, a row opens the shot; with the "
                     "station linked the run goes to it."), gap=80) +
            row(cell(learn_beep(), "The officer's beep, learned",
                     "Once a match: the officer sounds the timer beside it. Its tone and its loudness are kept, and "
                     "the line goes under it; the far beeps heard meanwhile are grey, as on Microphone. Common timers "
                     "beep near 1.5 kHz."),
                cell(companion_menu(), "The menu",
                     "The Companion's own rows: the beep learned, your rifle's unit; then Timer and Settings, as in "
                     "every timer."), gap=80) +
            row(cell(pick_unit(), "Your rifle's unit",
                     "The units in reach, nearest first, by the name on the unit's Kestrel page (HUD- and its number); "
                     "the linked one ticked. A tap on another links that one instead. Under them, Forget the unit, "
                     "red: it asks first."),
                cell(linking(), "Linking",
                     "This timer's own name, which the unit's question shows, and the unit it is asking. The unit "
                     "asks only while its timer is not armed (36.7). Cancel stops asking."), gap=80) +
            row(col(600, head("A STAGE, WITH THE COMPANION"),
                    note("<b>Make ready:</b> tap the preset on the unit, as now. The unit is armed, and tells the "
                         "StopWatch the stage time; the StopWatch listens."),
                    note("<b>Stand by, the beep:</b> the StopWatch hears it and starts the unit. If it missed it, a "
                         "tap on the unit starts it, as now, and the StopWatch follows the unit."),
                    note("<b>A beep from the next bay</b> is quieter than the officer's beside you and passes by. If "
                         "one did start it, holding the unit's bar arms it again, as now, and the StopWatch with it."),
                    note("<b>The link:</b> one protocol for the unit, the station and the timer (ADR-035). The "
                         "StopWatch reaches for the unit, and the two stay connected while both are awake and in "
                         "reach. A dark unit is out of reach.")), gap=80))


def unit_icon(colour, slash=False, waves=False):
    """The StopWatch on the unit's band: a round face with its two buttons, in the link's colour; slashed when it is
    out of reach (the station's link language: grey slashed, orange connected)."""
    body = (f'<circle cx="12" cy="13" r="8" fill="none" stroke="{colour}" stroke-width="2.6"/>'
            f'<path d="M6 4 L8.5 6.5 M18 4 L15.5 6.5" stroke="{colour}" stroke-width="2.6" stroke-linecap="round"/>'
            f'<path d="M12 13 L12 9" stroke="{colour}" stroke-width="2.4" stroke-linecap="round"/>')
    if slash:
        body += f'<path d="M3 3 L21 22" stroke="{colour}" stroke-width="2.6" stroke-linecap="round"/>'
    return f'<svg width="24" height="24" viewBox="0 0 24 24" style="display:block">{body}</svg>'


def unit_band(kind, timer, colour, slash=False):
    out = level_screen(kind, "level_right", "match", "2", timer=timer)
    x, y = (178, 277) if kind == "P" else (330, 169)
    return out[:-6] + box(x, y, 24, 24, unit_icon(colour, slash)) + "</div>"


def unit_snap(html_, caption):
    return f'<div class="unit">{html_}<div class="h" style="margin-top:14px">{caption}</div></div>'


def unit_stage_page():
    return page_p("Stage", [("Timer step", "5 s"), {"label": "Start timer on a shot", "toggle": False},
                            ("StopWatch", SW_NAME)])


def unit_sw_page():
    return page_p("StopWatch", [{"label": "Start timer on its beep", "toggle": True},
                                {"info": f"{SW_NAME}, linked"},
                                {"label": "Forget the StopWatch", "reset": True}])


def unit_allow():
    return unit_confirm("P", f"Link {SW_NAME}? It starts your stage timer on the beep.", "Link", "Not now", "#f57c00")


def B7():
    tbl = table(["When", "The StopWatch on the band"],
                [["Armed, it listens", "Orange"], ["Armed, out of reach", "Grey, slashed: a tap starts, as now"],
                 ["Running", "Orange, as armed"], ["No StopWatch linked", "Nothing: the band as today"]],
                width=600, widths=[230, 370])
    return (proposal(B7_TITLE, "For ADR-037. The unit's stage timer as it is (board 3.5 of the manual), with one more way to "
                               "start: the companion's beep. Drawn in the unit's look, at its pixels. Every start it "
                               "has today stays.") +
            row(unit_snap(unit_band("P", True, ORANGE), "Armed, the StopWatch listening"),
                unit_snap(unit_band("P", ("running", 0.87, "1:18"), ORANGE), "Started by the beep"),
                unit_snap(unit_band("P", True, "#9e9e9e", slash=True), "Armed, the StopWatch out of reach"),
                unit_snap(unit_allow(), "The first link asks"), gap=48) +
            row(unit_snap(unit_band("L", True, ORANGE), "Armed, in landscape"),
                col(600, head("ONE MARK, BESIDE THE TIME"),
                    note("While a StopWatch is linked, the band shows it beside the timer's time: orange while it "
                         "listens or the stage runs, grey and slashed when it is out of reach. The bar, the beeps "
                         "and the taps are as the manual's board 3.5 has them."),
                    tbl), gap=48) +
            row(unit_snap(unit_stage_page(), "Settings › Stage: one more row"),
                unit_snap(unit_sw_page(), "Settings › Stage › StopWatch"),
                col(600, head("ON THE UNIT"),
                    note("The StopWatch row is shown only while one is linked (the unit's rule: a row only while it "
                         "does something). Its page: start on its beep, on by default; its name; Forget, red, asks "
                         "first."),
                    note("Nothing else changes. The StopWatch is linked from the StopWatch (36.6), and the unit asks "
                         "once, as a phone does, so nobody's timer can start yours unasked. It is the one question "
                         "the unit asks before something that can be undone (Forget undoes it): a link lets another "
                         "device start the timer, so it is the owner's to allow."),
                    note("The question comes only while the unit's timer is not armed, so it never covers the level "
                         "in a stage; while it is armed, the StopWatch is told to wait. Not now, or no answer in "
                         "30 s, links nothing."),
                    note("Its own ADR, after ADR-036: on the link the three devices share (ADR-035), the unit tells "
                         "its stage timer as it changes (armed, the stage time, running) and takes the requests to "
                         "arm, start, stop and disarm it; measured first: two links at once, and the memory they "
                         "take.")), gap=48))


# ---- the states: what the timer is doing, what each button does in it ------------------------------------------------
B8_TITLE = "36.8 The states and the buttons: IPSC and PRS"
B9_TITLE = "36.9 The states and the buttons: the Companion, and its link"
B11_TITLE = "36.11 Carried over from the unit's menu"
TH = 0.32                              # a state's face, drawn small
TW = round(DEV * TH)                   # 175 px
LBL = 46                               # the state's name and line under its face
INK = "#55555a"                        # the arrows: one grey, so only a button's chip carries a button's colour
BOARD = "#f6f6f4"


def thumb(dev_html):
    """A face, small. It leaves the round checks, which measure a face at its full size."""
    h = dev_html.replace('class="scr rnd"', 'class="thumb"')
    return (f'<div style="width:{TW}px;height:{TW}px;overflow:hidden"><div style="transform:scale({TH});'
            f'transform-origin:0 0;width:{DEV}px;height:{DEV}px">{h}</div></div>')


class Chart:
    """A flow chart: the states where they stand, the arrows between them, each arrow's trigger beside it."""

    def __init__(self, w, h):
        self.w, self.h, self.nodes, self.parts, self.paths = w, h, {}, [], []

    def face(self, key, x, y, dev_html, name, sub=""):
        self.nodes[key] = (x, y, TW, TW)
        self.parts.append(box(x, y, TW, TW, thumb(dev_html)) +
                          box(x - 20, y + TW + 4, TW + 40, LBL, f'<div style="text-align:center;font-size:15px;'
                              f'line-height:19px;color:#161616;font-weight:600">{name}</div><div style="text-align:'
                              f'center;font-size:13px;line-height:16px;color:#6e6e73">{sub}</div>'))

    def text(self, key, x, y, w, h, name, sub="", dashed=False):
        self.nodes[key] = (x, y, w, h)
        border = "1.5px dashed #9a9a96" if dashed else "1.5px solid #c4c4c0"
        self.parts.append(box(x, y, w, h, f'<div style="height:100%;display:flex;flex-direction:column;'
                              f'justify-content:center;align-items:center;text-align:center;padding:0 10px">'
                              f'<div style="font-size:15px;font-weight:600;color:#161616">{name}</div>'
                              f'<div style="font-size:13px;line-height:16px;color:#6e6e73;margin-top:3px">{sub}</div>'
                              f'</div>', f"background:#fff;border:{border};border-radius:14px;box-sizing:border-box"))

    def at(self, key, side, t=0.5, out=0):
        """A point on a state's edge: side l, r, t (top) or b (bottom, under its name), t along it, out past it."""
        x, y, w, h = self.nodes[key]
        bottom = y + h + (LBL + 6 if h == TW and w == TW else 0)
        return {"l": (x - out, y + h * t), "r": (x + w + out, y + h * t), "t": (x + w * t, y - out),
                "b": (x + w * t, bottom + out)}[side]

    def arrow(self, pts, label=None, where=None, anchor="c", dashed=False):
        d = "M" + " L".join(f"{x:.0f} {y:.0f}" for x, y in pts)
        dash = ' stroke-dasharray="7 6"' if dashed else ""
        self.paths.append(f'<path d="{d}" fill="none" stroke="{INK}" stroke-width="2.2"{dash} '
                          f'marker-end="url(#ah)"/>')
        if label:
            if where is None:
                (x0, y0), (x1, y1) = pts[len(pts) // 2 - 1], pts[len(pts) // 2]
                where = ((x0 + x1) / 2, (y0 + y1) / 2)
            self.label(where, label, anchor)

    def loop(self, key, label):
        """The state stays, and something happens in it: a loop on its right side."""
        x, y, w, h = self.nodes[key]
        x1, ya, yb = x + w, y + h * 0.32, y + h * 0.68
        self.paths.append(f'<path d="M{x1} {ya:.0f} C{x1 + 64} {ya - 14:.0f}, {x1 + 64} {yb + 14:.0f}, {x1 + 4} '
                          f'{yb:.0f}" fill="none" stroke="{INK}" stroke-width="2.2" marker-end="url(#ah)"/>')
        self.label((x1 + 62, y + h / 2), label, "l")

    def label(self, where, label, anchor="c"):
        x, y = where
        shift = {"c": "translate(-50%,-50%)", "l": "translate(0,-50%)", "r": "translate(-100%,-50%)"}[anchor]
        self.parts.append(f'<div style="position:absolute;left:{x:.0f}px;top:{y:.0f}px;transform:{shift};'
                          f'background:{BOARD};padding:2px 4px;font-size:14px;line-height:22px;color:#161616;'
                          f'display:flex;flex-direction:column;gap:3px;align-items:'
                          f'{"flex-start" if anchor == "l" else "flex-end" if anchor == "r" else "center"}">'
                          f'{label}</div>')

    def html(self):
        defs = (f'<defs><marker id="ah" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="9" markerHeight="9" '
                f'orient="auto-start-reverse"><path d="M0 0 L10 5 L0 10 z" fill="{INK}"/></marker></defs>')
        svg = (f'<svg width="{self.w}" height="{self.h}" style="position:absolute;left:0;top:0;overflow:visible">'
               f'{defs}{"".join(self.paths)}</svg>')
        return (f'<div style="position:relative;width:{self.w}px;height:{self.h}px;margin-top:20px">{svg}'
                f'{"".join(self.parts)}</div>')


def chip(words, kind):
    """A trigger: a button's press in the button's colour (held: its words say so), a touch, or an event."""
    style = {"blue": f"background:{BLUE};color:#fff", "yellow": f"background:{YELLOW};color:#161616",
             "touch": "background:#fff;color:#161616;box-shadow:inset 0 0 0 1.5px #8a8a8e"}.get(kind)
    if style is None:
        return f'<span style="font-style:italic;color:#55555a;white-space:nowrap">{words}</span>'
    return (f'<span style="{style};border-radius:7px;padding:0 9px;font-weight:600;white-space:nowrap">'
            f'{words}</span>')


def line(*items):
    return f'<div style="display:flex;gap:6px;align-items:center;white-space:nowrap">{"".join(items)}</div>'


OR = '<span style="color:#9a9a96">or</span>'
C0, C1, C2 = 40, 470, 900              # the three columns of a chart
RA, RB = 90, 520                       # its two rows


def lower_half(c, blue, up_to):
    """The menu under Ready, Review beside it, a shot beside Review: the same in every timer."""
    xa, xb = C0 + 44, C0 + 84
    c.arrow([c.at("ready", "b", 44 / TW), (xa, RB)], None)
    c.arrow([(xb, RB), c.at("ready", "b", 84 / TW)], None)
    c.label((xa - 6, RB - 80), line(chip("tap the name", "touch")), "r")
    c.label((xb + 8, RB - 40), line(chip("Back", "yellow")), "l")
    # Ready and Review: two parallel diagonals, Review above, Back below
    a = c.at("ready", "b", 0.86)
    b = (C1 + 10, RB + 30)
    dx, dy = b[0] - a[0], b[1] - a[1]
    n = (dx * dx + dy * dy) ** 0.5
    px, py = -dy / n, dx / n                      # the perpendicular, down and to the left
    off = 26
    c.arrow([a, b], line(chip("Review", "yellow")), ((a[0] + b[0]) / 2 - 30 * px, (a[1] + b[1]) / 2 - 30 * py))
    c.arrow([(b[0] + off * px, b[1] + off * py), (a[0] + off * px, a[1] + off * py)], line(chip("Back", "yellow")),
            ((a[0] + b[0]) / 2 + (off + 30) * px, (a[1] + b[1]) / 2 + (off + 30) * py))
    then = line(chip("Ready", "blue"), "then", chip("Start", "blue")) if blue == "Ready" else line(chip(blue, "blue"))
    c.arrow([c.at("review", "t"), c.at(up_to, "b")], then,
            (C1 + TW / 2 + 12, (RA + TW + LBL + RB) / 2), "l")
    c.arrow([c.at("review", "r", 0.42), c.at("shot", "l", 0.42)], line(chip("tap a row", "touch")),
            ((C1 + TW + C2) / 2, RB + TW * 0.42 - 20))
    c.arrow([c.at("shot", "l", 0.6), c.at("review", "r", 0.6)], line(chip("Back", "yellow")),
            ((C1 + TW + C2) / 2, RB + TW * 0.6 + 20))


def run_chart(kind):
    """IPSC or PRS: Ready, Standby, the run on top; the menu, Review and a shot under them."""
    c = Chart(1280, RB + TW + LBL + 20)
    prs = kind == "PRS"
    if prs:
        c.face("ready", C0, RA, prs_time(), "Ready", "the stage time, then results")
        c.face("standby", C1, RA, ipsc_standby().replace("1 to 4", "1 to 3"), "Standby", "the wait, 1 to 3 s")
        c.face("run", C2, RA, prs_running(), "The stage", "the time left; the last 10 s in a tag")
        c.face("review", C1, RB, prs_review(), "Review", "each shot, its call")
        c.face("shot", C2, RB, prs_shot(), "A shot", "its call: Hit or Miss")
        c.face("menu", C0, RB, prs_menu(), "The menu", "rows open pages (36.0)")
    else:
        c.face("ready", C0, RA, ipsc_result(), "Ready", "Ready, then each result")
        c.face("standby", C1, RA, ipsc_standby(), "Standby", "the wait, 1 to 4 s")
        c.face("run", C2, RA, ipsc_running(), "The string", "each shot heard replaces the time")
        c.face("review", C1, RB, ipsc_review(), "Review", "every shot and its split")
        c.face("shot", C2, RB, ipsc_shot(), "A shot", "Not a shot · Put back")
        c.face("menu", C0, RB, ipsc_menu(), "The menu", "rows open pages (36.0)")
    cy = RA + TW / 2
    # Ready and Standby
    mid, bw, bh = (C0 + TW + C1) / 2, 124, 58
    c.text("made", mid - bw / 2, cy - bh / 2 - 22, bw, bh, "Made ready", "36.3" if prs else "36.2")
    c.arrow([(C0 + TW, cy - 22), c.at("made", "l")], line(chip("Ready", "blue")), (mid - bw / 2 - 30, cy - 74))
    c.arrow([c.at("made", "r"), (C1, cy - 22)], line(chip("Start", "blue")), (mid + bw / 2 + 28, cy - 74))
    c.arrow([(mid - 30, cy + bh / 2 - 22), (mid - 30, cy + 40), (C0 + TW, cy + 40)], line(chip("Back", "yellow")),
            (mid - 74, cy + 58))
    c.arrow([(C1, cy + 40), (mid + 20, cy + 40), (mid + 20, cy + 72), (C0 + TW, cy + 72)], line(chip("Cancel", "blue")),
            (mid + 66, cy + 58))
    # the beep starts the run
    c.arrow([c.at("standby", "r"), c.at("run", "l")],
            line(chip(f"the beep, {'1 to 3' if prs else '1 to 4'} s after Start", "event")),
            ((C1 + TW + C2) / 2, cy - 20))
    # in the run
    if prs:
        c.loop("run", line(chip("Hit", "yellow"), chip("marks a hit", "event")) + line(chip("a shot heard", "event")) +
               line(chip("30 s, 10 s left: beeps", "event")))
    else:
        c.loop("run", line(chip("a shot heard", "event")) + line(chip("a par: its beep", "event")))
    # the run's end, over the top
    top = 34
    x_run, x_ready = C2 + TW * 0.5, C0 + TW * 0.5
    end = (line(chip("time up: the long beep", "event"), OR, chip("Stop, held 1 s", "blue")) if prs
           else line(chip("Stop", "blue")))
    c.arrow([c.at("run", "t"), (x_run, top), (x_ready, top), c.at("ready", "t")], end, ((x_run + x_ready) / 2, top))
    lower_half(c, "Ready", "standby")
    c.loop("shot", line(chip("tap Hit or Miss", "touch")) + line(chip("tap Not a shot", "touch")) if prs
           else line(chip("tap Not a shot", "touch")) + line(chip("tap Put back", "touch")))
    return c.html()


def keeps_table():
    rows = [["A run (a string, a stage)", "at the beep; a cancelled wait leaves nothing",
             "each shot heard; Not a shot, a call, in Review", "each shot as it is heard; each change as made",
             "the next Start; 8 hours after the last run it is String 1 again (the clock)",
             "back in Ready with the run as far as heard, said kept"],
            ["A setting", "its default", "a tap; a number on Done", "at once, only if it changed", "never",
             "kept"],
            ["The tone found, the line from the range", "Find the tone, From the range",
             "found or set again", "on Use it, on Keep", "replaced by the next", "kept"],
            ["The officer's beep (ADR-037)", "Learn, then Keep", "learned again", "on Keep", "replaced by the next",
             "kept"],
            ["The unit, the station (ADR-037)", "linked (36.9)", "a tap on another unit", "when linked",
             "Forget, on either side", "kept"],
            ["The state itself", "Ready, at start-up", "a press, a touch, an event", "not saved",
             "-", "Ready: a wait or a countdown is never resumed"]]
    return table(["What", "Begins", "Changes", "Saved", "Ends", "After a restart"], rows, width=1280,
                 widths=[210, 230, 220, 200, 200, 220])


def button_table(rows):
    return table(["State", "Yellow", "Blue", "Touch", "Ends when"], rows, width=1280,
                 widths=[190, 210, 240, 260, 380])


IPSC_BUTTONS = [["Ready", "Review (once a string is kept)", "Ready", "the name: the menu", "Ready"],
                ["Made ready", "Back", "Start", "-", "Start, on the officer's call; Back"],
                ["Standby", "-", "Cancel", "-", "the beep (Running), Cancel (Ready)"],
                ["The string", "-", "Stop", "-", "Stop: the string closes, Ready shows it"],
                ["Review", "Back", "Ready", "a row: the shot", "Back, Ready"],
                ["A shot", "Back", "-", "Not a shot · Put back", "Back"],
                ["The menu and its pages", "Back", "Done, Keep, Use it where a page has them", "a row", "Back"]]
PRS_BUTTONS = [["Ready", "Review (once a stage is kept)", "Ready", "the name: the menu", "Ready"],
               ["Made ready", "Back", "Start", "-", "Start, on the officer's call; Back"],
               ["Standby", "-", "Cancel", "-", "the beep (Running), Cancel (Ready)"],
               ["The stage", "Hit", "Stop, held 1 s", "-", "time up (the long beep), or Stop held"],
               ["Review", "Back", "Ready", "a row: the shot", "Back, Ready"],
               ["A shot", "Back", "-", "Hit · Miss · Not a shot", "Back"]]


def B8():
    return (approved(B8_TITLE, "A timer is always in one state, and the state alone says what the face shows and "
                               "what each button does. An arrow is what moves it on: a button (its chip in the "
                               "button's colour), a touch, or what the timer hears or counts (grey). The faces are "
                               "those of boards 36.2 and 36.3.") +
            '<div style="height:28px"></div>' + head("IPSC") + run_chart("IPSC") + button_table(IPSC_BUTTONS) +
            '<div style="height:40px"></div>' + head("PRS") + run_chart("PRS") + button_table(PRS_BUTTONS) +
            row(col(620, head("THE MACHINE"),
                    note("One task owns the timer: its state and the run's record. The audio task, on the codec's "
                         "clock, posts what it hears (a shot at sample n from the beep); the buttons, the touch and "
                         "the link post presses; a timer posts the wait's end and the time's end. Nothing else "
                         "changes the state."),
                    note("The state is one word in memory: Ready, Standby or Running (and Armed for the "
                         "Companion). Each face is drawn from the state and the record, never kept apart from "
                         "them, so what the screen says is what the timer is doing; the words beside the buttons "
                         "come from the same table as what the buttons do.")),
                col(620, head("A RESTART, IN ANY STATE"),
                    note("Reboot, from the red button's menu, in any state. It comes back in Ready: the run as far "
                         "as it was heard, said kept (36.5); a wait is not resumed, and a stage's countdown is not "
                         "either: the officer's timer is the official one (IPSC 9.10)."),
                    note("PRS after Time: the microphone listens 5 s more, so a shot within 0.3 s still counts "
                         "and a later one is kept as late; Start ends it.")), gap=40) +
            '<div style="height:28px"></div>' + head("WHAT THE TIMER KEEPS") + keeps_table())


def companion_chart():
    c = Chart(1280, RB + TW + LBL + 20)
    c.face("ready", C0, RA, companion_time(), "Between stages", "the stage time, then results")
    c.face("armed", C1, RA, companion_armed(), "Armed", "far beeps: counted, passed by")
    c.face("run", C2, RA, companion_running(), "The stage", "started with the unit")
    c.face("menu", C0, RB, companion_menu(), "The menu", "rows open pages (36.0)")
    c.face("review", C1, RB, ipsc_review().replace("Start", "Arm"), "Review", "every shot and its split")
    c.face("shot", C2, RB, ipsc_shot(), "A shot", "Not a shot · Put back")
    cy = RA + TW / 2
    mid1 = (C0 + TW + C1) / 2
    c.arrow([c.at("ready", "r", 0.42), c.at("armed", "l", 0.42)], line(chip("Arm", "blue"), OR,
                                                                         chip("the unit armed", "event")),
            (mid1, cy - 32))
    c.arrow([c.at("armed", "l", 0.58), c.at("ready", "r", 0.58)], line(chip("Disarm", "yellow"), OR,
                                                                         chip("the unit disarmed", "event")),
            (mid1, cy + 32))
    mid2 = (C1 + TW + C2) / 2
    c.arrow([c.at("armed", "r", 0.42), c.at("run", "l", 0.42)],
            line(chip("the officer's beep", "event")) + line(chip("Start", "blue"), OR,
                                                             chip("the unit started", "event")),
            (mid2, cy - 46))
    c.arrow([c.at("run", "l", 0.6), c.at("armed", "r", 0.6)], line(chip("the unit armed again", "event")),
            (mid2, cy + 30))
    c.loop("run", line(chip("a shot heard", "event")))
    top = 34
    x_run, x_ready = C2 + TW * 0.5, C0 + TW * 0.5
    c.arrow([c.at("run", "t"), (x_run, top), (x_ready, top), c.at("ready", "t")],
            line(chip("time up", "event"), OR, chip("Stop, held 1 s", "blue"), OR, chip("the unit stopped", "event")),
            ((x_run + x_ready) / 2, top))
    lower_half(c, "Arm", "armed")
    c.loop("shot", line(chip("tap Not a shot", "touch")) + line(chip("tap Put back", "touch")))
    return c.html()


def link_chart():
    """The link to the rifle's unit, seen from both ends; the unit's band says which state it is in."""
    c = Chart(1280, 340)
    w, h, y = 168, 104, 48
    xs = [0, 371, 742, 1112]
    c.text("none", xs[0], y, w, h, "Not linked", "no unit; the band as today")
    c.text("ask", xs[1], y, w, h, "Asking", "Linking: this timer's name")
    c.text("conn", xs[2], y, w, h, "Connected", "both awake, in reach; the band, armed: orange")
    c.text("lost", xs[3], y, w, h, "Out of reach", "one dark, or too far; the band, armed: grey, slashed")
    group = box(xs[2] - 18, y - 30, xs[3] + w - xs[2] + 36, h + 56, "",
                "border:1.5px dashed #9a9a96;border-radius:18px")
    c.parts.insert(0, group + box(xs[2] - 4, y - 27, 400, 22, '<div style="font-size:13px;color:#6e6e73">Linked: '
                                                             'kept across restarts, on both ends</div>'))
    ym = y + h / 2

    def pair(a, b, fwd, back):
        gx = (c.at(a, "r")[0] + c.at(b, "l")[0]) / 2
        c.arrow([c.at(a, "r", 0.4), c.at(b, "l", 0.4)], fwd, (gx, y + h * 0.4 - 18))
        if back:
            c.arrow([c.at(b, "l", 0.64), c.at(a, "r", 0.64)], back, (gx, y + h * 0.64 + 18))
    pair("none", "ask", line(chip("tap a unit", "touch")), None)
    pair("ask", "conn", line(chip("the unit: Link", "event")), None)
    pair("conn", "lost", line(chip("no answer", "event")), line(chip("found again", "event")))
    # refused or cancelled: back under
    ya = y + h + 70
    c.arrow([c.at("ask", "b", 0.5), (xs[1] + w / 2, ya), (xs[0] + w * 0.66, ya), c.at("none", "b", 0.66)],
            line(chip("Cancel", "yellow"), OR, chip("the unit: Not now, or 30 s", "event")),
            ((xs[0] + xs[1] + w) / 2 + 20, ya + 22))
    yf = y + h + 130
    xg = (xs[2] + xs[3] + w) / 2                  # under the middle of Linked: Forget leaves either state
    c.arrow([(xg, y + h + 26), (xg, yf), (xs[0] + w * 0.3, yf), c.at("none", "b", 0.3)],
            line(chip("Forget, on the StopWatch or the unit", "event")), ((xs[1] + xs[2]) / 2 + 80, yf + 22))
    return c.html()


COMPANION_BUTTONS = [["Between stages", "Review (once a run is kept)", "Arm", "the name: the menu",
                      "Arm, or the unit armed"],
                     ["Armed", "Disarm", "Start", "-", "the beep, Start, the unit started (The stage); Disarm, "
                                                        "the unit disarmed (Between stages)"],
                     ["The stage", "-", "Stop, held 1 s", "-", "time up, Stop held, the unit stopped; the unit armed "
                                                               "again (Armed)"],
                     ["Review", "Back", "Arm", "a row: the shot", "Back, Arm"],
                     ["A shot", "Back", "-", "Not a shot · Put back", "Back"]]


def B9():
    return (proposal(B9_TITLE, "For ADR-037. The Companion and the unit share one armed state and one stage: whichever end moves "
                               "it, the other follows over the link. Grey arrows marked 'the unit' are what the unit "
                               "sends; the unit's own taps and holds are as the manual's board 3.5 has them.") +
            '<div style="height:28px"></div>' + head("THE COMPANION") + companion_chart() + button_table(COMPANION_BUTTONS) +
            '<div style="height:40px"></div>' + head("THE LINK TO THE RIFLE'S UNIT") + link_chart() +
            row(col(620, head("WHO OWNS WHAT"),
                    note("The unit owns its stage timer, as today: armed, running, its time. The StopWatch sends it "
                         "requests (arm, start at this moment, disarm, stop) and shows what the unit answers; with "
                         "no unit linked, the StopWatch is its own."),
                    note("A start the StopWatch heard carries the beep's moment: the unit starts its countdown "
                         "from it, back-dated by the time the radio took."),
                    note("The link is the one the unit, the station and the timer share (ADR-035). Once linked, "
                         "the two connect whenever both are awake and in reach, and stay connected; a dark unit "
                         "is out of reach.")),
                col(620, head("WHEN THE LINK FAILS"),
                    note("Out of reach while armed: the StopWatch still listens and counts its own shots; the unit "
                         "starts on a tap, as now. When the two meet again, the unit's state wins."),
                    note("A restart of either end comes back linked, the StopWatch in Between stages; if the unit "
                         "is armed, the next connection arms it again."),
                    note("Forget, with the two connected, ends the link on both. Apart, it ends where it is "
                         "pressed: the other says not linked, or out of reach, until it is linked again or "
                         "forgotten there too.")), gap=40) +
            row(cell(timer_choice(companion=True), "Timer, with the Companion",
                     "The third choice of the Timer row, once the Companion is built."),
                cell(station_page(), "The station",
                     "Settings gains a Station page: the planning station's timer link (35.15), in the station's link "
                     "look: orange, linked and quiet; green with waves while a string goes. Forget asks first. It is "
                     "linked from the station, and the timer asks once before it takes the link."), gap=80))


# ---- the menu tree ----------------------------------------------------------------------------------------------------
tn, tch, ttree = sb.tn, sb.tch, sb.ttree

IPSC_TREE = ttree(
    "IPSC",
    tn("Ready · the result", tch(note="Ready before the first string; then the last shot's time, the count, the "
                                      "first shot"), k="root", board="36.2"),
    tn("Ready, then Start (blue twice)", "",
       tn("Standby", tch(note="the random wait; Cancel (blue) before the beep")),
       tn("The string", tch(note="each shot heard: its time, the count, the split; Stop (blue)")), k="page"),
    tn("Review (yellow)", tch(note="every shot and its split; Ready (blue)"),
       tn("A shot", tch(note="Not a shot · Put back"), k="page"), k="page"),
    tn("The menu (the name at the foot)", "",
       tn("Start", tch("Random 1 to 4 s", "Fixed, 3 s", "On the button", d="Random 1 to 4 s"), k="page"),
       tn("Par", tch("Off", "0.5 to 60 s", d="Off", note="one more beep, for practice"), k="page", board="36.2"),
       tn("Microphone", tch(note="the bar: shots counted, sounds not, the line"),
          tn("The line", tch(note="by hand, 1 dB a tap, kept for each gun")),
          tn("Gun", tch("Unsuppressed", "Suppressed, or a .22 rifle", "Suppressed .22", d="Unsuppressed",
                        note="each its own line")),
          tn("Shots at least", tch("0.05 s", "0.08 s", "0.12 s", "0.25 s apart", d="0.05 s", note="an echo is no shot")),
          tn("From the range", tch(note="not built yet: the bays, 10 s; then one shot here"), k="page"), k="page",
          board="36.4"),
       tn("Timer", tch("IPSC", "PRS"), k="page", board="36.5"),
       tn("Settings", tch(note="the timer's own; below")), k="page"))

PRS_TREE = ttree(
    "PRS",
    tn("Ready · the result", tch(note="the stage time; after: hits of shots, the last shot's time"), k="root",
       board="36.3"),
    tn("Ready, then Start (blue twice)", "",
       tn("The stage", tch(note="the time left, a ring; shots and hits; Hit (yellow), Stop (blue, held 1 s)")),
       tn("The last 10 s", tch(note="the time in a tag"), cond=True),
       tn("Time", tch(note="the long beep; shots after it said apart")), k="page"),
    tn("Review (yellow)", tch(note="each shot, its time, its call; Ready (blue)"),
       tn("A shot", tch("Hit", "Miss", note="the call, ticked; Not a shot"), k="page"), k="page"),
    tn("The menu (the name at the foot)", "",
       tn("Stage time", tch(note="the number editor"), k="page"),
       tn("Start", tch("Random 1 to 3 s", "On the button", d="Random 1 to 3 s")),
       tn("Warnings", tch("30 s and 10 s", "10 s", "None", d="30 s and 10 s")),
       tn("Microphone", tch(note="as IPSC's"), k="page"),
       tn("Timer", tch("IPSC", "PRS"), k="page"),
       tn("Settings"), k="page"))

COMPANION_TREE = ttree(
    "Companion",
    tn("Between stages · the result", tch(note="the rifle's stage time; after: the seconds to spare; Arm (blue)"),
       k="root", board="36.6"),
    tn("Armed: listening", tch(note="armed on the unit or by blue; far beeps passed by, counted; Start (blue) by "
                                    "hand; Disarm (yellow)"),
       tn("The stage", tch(note="started by the beep, with the unit; its own shots; Stop (blue, held 1 s)")),
       tn("Time", tch(note="the beep to the last shot, the time to spare")), k="page"),
    tn("Review (yellow)", tch(note="every shot and split"),
       tn("A shot", tch(note="Not a shot · Put back"), k="page"), k="page"),
    tn("The menu (the name at the foot)", "",
       tn("The officer's beep", tch(note="Learn: the officer sounds it beside it; Keep"), k="page"),
       tn("Your rifle's unit", tch(note="the units in reach, nearest first, the linked one ticked"),
          tn("Linking", tch(note="this timer's name; answer on the unit"), k="page"),
          tn("Forget the unit", tch(note="asks first"), k="reset"), k="page"),
       tn("Timer", tch("IPSC", "PRS", "Companion"), k="page"),
       tn("Settings"), k="page"))

UNIT_TREE = ttree(
    "On the unit",
    tn("The band", tch(note="the StopWatch beside the timer's time: orange, or grey and slashed"), board="36.7"),
    tn("Settings › Stage › StopWatch", tch(note="while one is linked; its row shows its name"),
       tn("Start timer on its beep", tch("On", "Off", d="On")),
       tn("Its name", k="info"),
       tn("Forget the StopWatch", tch(note="asks first"), k="reset"), k="page", cond=True, board="36.7"),
    tn("Link this StopWatch?", tch("Link", "Not now", note="once, the first time; only while the timer is not "
                                                            "armed"), cond=True))

TIMER_SETTINGS_TREE = ttree(
    "Settings",
    tn("Sound", "",
       tn("Tone", tch(note="the tone found; the row runs the finder: a sweep, heard by its own microphone, weighed "
                           "for earmuffs; Use it · Back"), k="page"),
       tn("Loudness", tch("Full", "Half", d="Full")),
       tn("Test the beep"), k="page", board="36.4"),
    tn("Screen", "",
       tn("Skin", tch("Standard", "Claude", "DeepSeek", d="Standard", note="restarts"), k="page"),
       tn("Brightness", tch("10 to 100%", d="80%"), k="page"), k="page"),
    tn("Wi-Fi", tch("On", "Off", d="On", note="and how it stands"),
       tn("Set-up code", tch(note="while it has no network; scanned with the phone"), k="page"),
       tn("Remote control", tch("On", "Off", d="Off", note="asks before it is turned on")),
       tn("Forget network", tch(note="asks first"), k="reset"), k="page", board="36.11"),
    tn("Power", tch(note="the battery, and whether it charges"),
       tn("Dark after", tch("1 min", "5 min", "10 min", "Never", d="5 min"), k="page"),
       tn("Off after", tch("10 min", "30 min", "Never", d="30 min", note="on battery"), k="page"), k="page",
       board="36.11"),
    tn("Version", tch(note="the timer's name; Check for update, Install, Restart"), k="page"), board="36.5")

STATION_TREE = ttree(
    "In Settings",
    tn("Station", tch(note="the link's state"),
       tn("Forget the station", tch(note="asks first"), k="reset"), k="page", board="36.9"))

TIMER_LATER = ttree(
    "Not drawn yet",
    tn("Steel Challenge, IDPA, USPSA", tch(note="their own timers: the same face"), k="later"),
    tn("Par drills for practice", tch(note="a start, pars, repeats"), k="later"),
    tn("The hit factor on the timer", tch(note="the station scores it today (35.15)"), k="later"),
    tn("Hits heard", tch(note="steel's ring, timed by its range: a probe first"), k="later"),
    tn("The squad from the station", tch(note="who shoots next, on the face"), k="later"),
    tn("Past strings", tch(note="today's are kept; compared side by side"), k="later"),
    tn("The walkthrough", tch(note="a countdown that counts no shots"), k="later"))

TREE_LEGEND = ('<div class="legend">'
               '<span><b>A line</b>: a tap opens it</span>'
               '<span><b style="color:#b34d00">Orange name</b>: a page</span>'
               '<span><b>a · b · c</b>: its choices, <span style="color:#b34d00">the default</span> in orange</span>'
               '<span><b>Dashed line</b>: shown only when it applies</span>'
               '<span><b style="color:#c62828">Red</b>: asks first, it cannot be undone</span>'
               '<span><i>Grey</i>: information</span>'
               '<span><b style="color:#9a9a96">Pale</b>: not drawn yet</span>'
               '<span><span style="font-size:12px;border:1px solid #c4c4c0;border-radius:6px;padding:0 5px">36.n'
               '</span>: the board that draws it</span></div>')


def B0():
    return (sb.TREE_CSS + approved(B0_TITLE, "Two timers on one face, IPSC and PRS, for the officer; each has a "
                                             "menu at the foot of its screen, and the "
                                             "timer's own settings under it. A run is worked on the two buttons "
                                             "alone. A setting is kept the moment it is made; a number and a "
                                             "routine's result are kept on blue (Done, Keep, Use it), and Back "
                                             "leaves them, as on the unit.") +
            row(col(1264, TREE_LEGEND), top=20) +
            row(col(620, IPSC_TREE, '<div style="height:22px"></div>', PRS_TREE),
                col(620, TIMER_SETTINGS_TREE, '<div style="height:22px"></div>', TIMER_LATER), top=24) +
            row(col(400, head("A TIMER, A FACE"),
                    note("Each discipline is a timer: its start, what it counts, what it shows big. They share "
                         "the face, the buttons and the settings, so a new one (Steel Challenge, IDPA) is a few "
                         "rows, not a new device.")),
                col(400, head("THE BUTTONS"),
                    note("Blue moves the run on: Ready, Start, Stop, Done. Yellow is the screen's other button: "
                         "Review, Back, Hit. Board 36.8 draws every state with its buttons.")), gap=40) +
            '<div style="height:36px"></div>' + head("WITH ADR-037: THE COMPANION AND THE STATION") +
            row(col(620, COMPANION_TREE),
                col(620, UNIT_TREE, '<div style="height:22px"></div>', STATION_TREE,
                    note("Linked, the timer is the station's timer (35.15): each run goes to the station as it ends, "
                         "and the station's stage gives the PRS stage time. A Companion with a unit in reach takes its "
                         "stage time from the unit.")), top=16))


# ---- her timer: the girls' skins (Claude, DeepSeek) -------------------------------------------------------------------
# ---- the unit's settings the timer lacked (settings.md) ---------------------------------------------------------------
QR_SIDE, QR_Y = 236, 78


# A set-up code as the timer makes one, for a timer and a code that are not real: 33 squares a side, a row a number
QR = (
    "1fce5307f 1058a5c41 174937d5d 1751fef5d 174a1785d 10512cd41 1fd55557f 844c00 1f74edcaa 5368bc47 4cdec0c2 "
    "e0e36aa6 a59cceb2 153246445 354ac4b2 78e45f95 a7bee13a 78642c43 11d424432 13a332c65 1e0e8330 121a96ce5 "
    "127de5460 13a370a5f 135dfd1f9 1b42f1f 1fd5bcd52 104b06f15 175ae91fb 175756e34 17597de6e 105706934 "
    "1fddbd362"
).split()


def qr():
    """The code as the timer draws it: black on white, its quiet edge white too, so a phone reads it in any skin."""
    rows = [[int(b) for b in f"{int(h, 16):0{len(QR)}b}"] for h in QR]
    n = len(rows) + 4
    px = QR_SIDE / n
    cells = "".join(f'<rect x="{(x + 2) * px:.2f}" y="{(y + 2) * px:.2f}" width="{px + .3:.2f}" height="{px + .3:.2f}"/>'
                    for y, r in enumerate(rows) for x, v in enumerate(r) if v)
    return (f'<div style="position:absolute;left:{R - QR_SIDE // 2}px;top:{QR_Y}px;width:{QR_SIDE}px;height:{QR_SIDE}px;'
            f'background:rgb(255,255,255);border-radius:10px"><svg width="{QR_SIDE}" height="{QR_SIDE}" '
            f'style="fill:rgb(0,0,0)">{cells}</svg></div>')


def settings_offered():
    inner = (menu_title("Settings") + action_row(0, "Update available", "v1.6.0") + list_row(1, "Sound") +
             list_row(2, "Screen"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 6))


def wifi_page(known=True):
    inner = menu_title("Wi-Fi") + switch_row(0, "Wi-Fi", True, "Connected" if known else "Not set up")
    if known:
        inner += switch_row(1, "Remote\ncontrol", False, careful=True) + list_row(2, "Forget network", bg=DANGER)
    else:
        inner += list_row(1, "Set-up code")
    return device(inner, yellow="Back", status="")


def wifi_code():
    inner = (tc(36, "Set-up code", CAP, CAPTION) + qr() + tc(326, "scan it with the phone app", CAP, CAPTION) +
             tc(358, "ESP SoftAP Provisioning", CAP))
    return device(inner, yellow="Back", status="")


def asks_remote():
    inner = (menu_title("Remote control") + tc(128, "Anyone on the network", BODY) + tc(166, "can then control the timer", BODY) +
             list_row(1, "Turn on", bg=DANGER, y0=132))
    return device(inner, yellow="Back", status="")


def power_page():
    inner = (menu_title("Power") + list_row(0, "Dark after", "5 min") + list_row(1, "Off after", "30 min") +
             tc(326, "Battery 82%, charging", CAP, CAPTION))
    return device(inner, yellow="Back", status="")


def dark_after():
    inner = (menu_title("Dark after") + choice_row(0, "1 min") + choice_row(1, "5 min", tick=True) + choice_row(2, "10 min"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 4))


BOLT = ('<svg width="14" height="22" viewBox="0 0 14 22" style="display:inline-block;margin-left:6px;vertical-align:-3px">'
        f'<path d="M8.5 0 L0 12.5 H6 L4.5 22 L14 8.5 H7.5 Z" fill="{CAPTION}"/></svg>')


def ready_charging():
    if sb.SKIN != "standard":               # her Ready: the timer's name at the top, the battery with the caption at the foot
        name = tap(R - 62, 62, 124, 48, centred(f"PRS{DOWN}", BODY), radius=24).replace("--tap:1;", "")
        inner = (name + number(mmss(PRS_STAGE)) + tc(LINE_Y, "warns at 30 s and 10 s left", CAP, CAPTION) +
                 tc(344, f"Stage time · 82%{BOLT}", CAP, CAPTION))
        return device(inner, blue="Ready", status="")
    inner = (tc(CAP_Y, "Stage time", CAP, CAPTION) + number(mmss(PRS_STAGE)) +
             tc(LINE_Y, "warns at 30 s and 10 s left", CAP, CAPTION) + pill("PRS"))
    return device(inner, blue="Ready", status=f"82%{BOLT}")


def version_fell_back():
    inner = (menu_title("Version") + tc(104, "owmc-timer-7654321", CAP, CAPTION) + tc(142, "v1.5.0", BODY) +
             list_row(1, "Check for update") +
             f'<div style="position:absolute;left:0;top:320px;width:{D}px;text-align:center">{tag("v1.6.0 did not start")}'
             '</div>')
    return device(inner, yellow="Back", status="")


def B11():
    return (approved(B11_TITLE, "What the unit's menu had and the timer's lacked (settings.md), in the unit's words. "
                                "Settings is: Update available (when there is "
                                "one), Sound, Screen, Wi-Fi, Power, Version.") +
            row(cell(wifi_page(known=False), "Wi-Fi, not set up yet",
                     "A new timer. The first row is the switch, orange when on, and says how Wi-Fi stands; Set-up code is "
                     "there only while it has no network. On the Version page, Check for update reads Set up Wi-Fi until then, and leads here."),
                cell(wifi_code(), "The set-up code",
                     "Scanned with the phone, which gives the timer its network, as the unit's. Black on white in every "
                     "skin, so any phone reads it. Open for 10 minutes after Wi-Fi is switched on; then it says so."),
                gap=80) +
            row(cell(wifi_page(), "Wi-Fi, once it has a network",
                     "Connected or Connecting; after ten minutes without its network it gives up, and the switch is off with "
                     "No network beside it. Switched off, the radio takes nothing from the battery for a "
                     "day at a range. Remote control has the unit's mark of a setting that can do harm. Forget network, in "
                     "red, asks first."),
                cell(asks_remote(), "Remote control asks first",
                     "Off at first. On, anyone on the same Wi-Fi can press the timer's buttons from a PC, so it asks, as "
                     "the unit does; Back leaves it off. Turning it off asks nothing."), gap=80) +
            row(cell(power_page(), "Power",
                     "Two rows now: Dark after beside Off after. Under them the battery, and whether it charges."),
                cell(dark_after(), "Dark after",
                     "The unit's Idle timeout, its four choices; Never is one scroll down, for a timer on a barricade "
                     "whose stage time is read between shooters."), gap=80) +
            row(cell(ready_charging(), "Charging, said",
                     "A bolt beside the battery, while a run can start; the green light stays off."),
                cell(settings_offered(), "An update, first",
                     "The first row of Settings, in orange, and only when there is one, as on the unit. It opens "
                     "Version, where Install is."), gap=80) +
            row(cell(version_fell_back(), "A firmware that did not start",
                     "The timer went back to the one before by itself (ADR-029), and says which one failed; it is not "
                     "offered again.", ), gap=80))


# In her skin the timer is hers, and alive: her face is XiaomanHID's (the owner's desktop companion, the same two
# girls), moved by its own engine (blinks, glances, eased changes of expression), and the time is told by shapes as
# well as by figures: the string as dots on a dial, the stage's time as her wreath, sounds as ripples. her_motion.py
# draws these screens moving (docs/user_manual/build/motion); a still board shows a frame of each.
# Her faces and what each means: eyes closed, listening for the beep; the beep, her eyes and mouth open with it;
# smile, ready, or a stage done; focus, watching a stage; happy, hello or a result; laughing, a clean stage only;
# dizzy, a restart that kept the string; thinking, something to sort out; shy, asking the unit; sleepy, going off.
MOTION = pathlib.Path(__file__).resolve().parents[3] / "user_manual" / "build" / "motion"


def motion(name, moving=False):
    """Her screen from her_motion.py: moving (an animated WebP) or the still the boards show."""
    path = MOTION / f"{sb.SKIN}_{name}.{'webp' if moving else 'png'}"
    if not path.exists():
        sys.exit(f"{path.name} is missing: run her_motion.py first (it needs a XiaomanHID checkout)")
    kind = "image/webp" if moving else "image/png"
    uri = f"data:{kind};base64," + base64.b64encode(path.read_bytes()).decode()
    return f'<img class="her" src="{uri}" width="{D}" height="{D}" style="position:absolute;left:0;top:0">'


def her_backdrop():
    """Her face at half, still, behind a page that is only read or tapped (her_motion.py's backdrop)."""
    path = MOTION / f"{sb.SKIN}_backdrop.jpg"
    if not path.exists():
        sys.exit(f"{path.name} is missing: run her_motion.py first (it needs a XiaomanHID checkout)")
    uri = "data:image/jpeg;base64," + base64.b64encode(path.read_bytes()).decode()
    return f'<img src="{uri}" width="{D}" height="{D}" style="position:absolute;left:0;top:0">'


def her_hello(moving=False):
    return device(motion("hello", moving), status="")


def her_going_off(moving=False):
    return device(motion("off", moving), status="")


def _ipsc_idle(moving=False):
    return device(motion("idle", moving), blue="Ready", status="")


def _ipsc_ready(moving=False):
    return device(motion("ready", moving), yellow="Back", blue="Start", status="")


def _prs_made_ready(moving=False):
    return device(motion("prs_made_ready", moving), yellow="Back", blue="Start", status="")


def _ipsc_standby(moving=False):
    return device(motion("standby", moving), blue="Cancel", status="")


def _ipsc_running(n=9, moving=False):
    return device(motion("string", moving), blue="Stop", status="")


def _ipsc_result(moving=False):
    return device(motion("result", moving), yellow="Review", blue="Ready", status="")


def _prs_running(at=43.0, moving=False):
    return device(motion("stage", moving), yellow="Hit", blue=HOLD_STOP, status="")


def _prs_last(at=82.0):
    return device(motion("stage_last"), yellow="Hit", blue=HOLD_STOP, status="")


def _prs_time(moving=False):
    return device(motion("time", moving), yellow="Review", blue="Ready", status="")


def her_prs_clean(moving=False):
    return device(motion("time_clean", moving), yellow="Review", blue="Ready", status="")


def _companion_running(at=38.0, moving=False):
    return device(motion("companion_run", moving), blue=HOLD_STOP, status="")


def _companion_armed(moving=False):
    return device(motion("armed", moving), yellow="Disarm", blue="Start", status="")


def _kept(moving=False):
    return device(motion("kept", moving), yellow="Review", blue="Ready", status="")


def _prs_ready(moving=False):
    return device(motion("prs_ready", moving), blue="Ready", status="")


def _companion_idle(moving=False):
    return device(motion("companion_idle", moving), blue="Arm", status="")


def _companion_time(moving=False):
    return device(motion("companion_time", moving), yellow="Review", blue="Arm", status="")


def _low_battery(moving=False):
    return device(motion("low_battery", moving), yellow="Review", blue="Ready", status="")


def _none_heard(moving=False):
    return device(motion("none_heard", moving), yellow="Microphone", blue="Ready", status="")


def _linking(moving=False):
    return device(motion("linking", moving), yellow="Cancel", status="")


B10_TITLE = "36.10 Her timer, alive"


def B10():
    return (approved(B10_TITLE, "In her skin the timer is hers, and alive: on every screen her whole face is the "
                                "background, moved by the same engine as on the owner's desktop companion, "
                                "XiaomanHID's: she blinks, glances about and eases from one expression to the next. "
                                "Where figures are read over her, her face is dimmed to half. The time is told by "
                                "shapes as well as figures: a string's shots land on a dial, a stage's time is her "
                                "wreath, a sound is a ripple. Every number that is read stays where Standard has it, "
                                "at its size; the buttons' words stay on the rim. The screens here move: each loops.") +
            row(cell(her_hello(True), "Hello",
                     "Starting: the screen fades up on her waking, sleepy, then happy, and her bubble says the "
                     "timer's name. She speaks in a bubble, as on XiaomanHID."),
                cell(_ipsc_idle(True), "Ready",
                     "Nothing timed yet: she is the screen, alive, undimmed. Blue makes ready, and her bubble then says "
                     "Ready and when the beep comes (36.2). The timer's name is the tag at the top, under the battery: in her skin it is there on "
                     "every screen that has a menu, so the rim stays free for the dial and the wreath."), gap=80) +
            row(cell(_ipsc_standby(True), "Standby: she holds her breath",
                     "Blue pressed: she shuts her eyes and the dark closes in from the rim while the random wait "
                     "runs, at one pace whatever the wait, so it never tells the wait's length. On the beep her eyes "
                     "and mouth open with it and a ripple goes out from her."),
                cell(_ipsc_running(moving=True), "The string: the dial",
                     "12 o'clock is the beep, one turn 20 s. Each shot heard lands as a dot where its time falls, "
                     "ringed as it lands; the arc from the beep to the newest is hers. Pairs sit close, a reload "
                     "leaves a gap. Her face is dimmed to half behind the figures (tried without first: white "
                     "figures on her pale skin could not be read), and she looks toward each shot."), gap=80) +
            row(cell(_ipsc_result(True), "The result: the string's signature",
                     "The dial keeps the whole string, its rhythm at a glance: the draw, the pairs, the reloads. "
                     "Behind it she is happy, then smiles; she never judges a time. The caption goes to the foot, "
                     "the battery in it."),
                cell(_prs_running(moving=True), "A stage: her wreath",
                     "The stage's time left is her wreath, over the top of the round: a petal for every 3 s, lying "
                     "along the ring. As the time runs it closes in toward 12 o'clock from both ends, each petal "
                     "drifting off outward. From 10 s left the petals turn her red, she looks up, and the figures "
                     "sit in the look-here tag, as in Standard. The figures keep Standard's size: they are read from "
                     "the rifle."), gap=80) +
            row(cell(her_prs_clean(True), "Time, a clean stage",
                     "The wreath blooms back as the score, a petal for each shot from its left end over the top to "
                     "its right; every one a hit and none late, and she laughs as the petals burst. The one time "
                     "she laughs."),
                cell(_prs_time(True), "Time, with misses",
                     "A miss is a bud in the wreath, where it fell in the stage's order. She smiles: she never "
                     "frowns at a miss."), gap=80) +
            row(cell(_companion_armed(True), "Armed: listening",
                     "The Companion (ADR-037) armed: she listens with her eyes shut, her head tipped. A far beep comes in from "
                     "the rim as a faint grey ripple: she opens one eye toward it, and it is counted, passed by. The "
                     "officer's beep: her eyes and mouth open, a bright ripple, and the stage starts."),
                cell(_kept(True), "Back after a restart: dizzy",
                     "The timer restarted in a string and kept every shot heard: she is dizzy, then smiles, and the "
                     "string is all there."), gap=80) +
            row(cell(her_going_off(True), "Going off",
                     "She grows sleepy, shuts her eyes, and the screen fades out as XiaomanHID's does: with these words "
                     "when the timer goes off, and without them when only its screen goes dark, after 5 minutes."),
                col(600, head("HER ENGINE, ON THE TIMER"),
                    note("XiaomanHID composes her face from layers (her hair, eyes, brows, mouth, each a part of "
                         "her own picture) and moves them on a 10 ms clock: blinks every 2.5 to 6 s, glances, a head "
                         "that turns with her expression, eased changes. Its pack is baked for each screen's shape: "
                         "the timer needs a round one, and two new faces of hers (listening, and the beep)."),
                    note("Her faces: eyes shut, listening for the beep; eyes and mouth open, the beep; smile, ready "
                         "or a stage done; focus, a stage; happy, hello or a result; laughing, a clean stage; dizzy, "
                         "a restart; thinking, something to sort out; shy, asking the unit; sleepy, going off or a "
                         "low battery."),
                    note("Her other screens (PRS Ready, the Companion's, low battery, No shots heard, Linking) are "
                         "drawn the same way, on boards 36.3, 36.5 and 36.6."),
                    note("What the timer does is never late for her: the shots are timed on the codec's sample "
                         "clock, the number is drawn before her frame, and a frame of hers that would be late is "
                         "skipped.")), gap=80))


HER_BOARD = ("36.10_timer_her", "TimerHer", B10_TITLE, B10)


BOARDS = [("36.0_timer_tree", "TimerTree", B0_TITLE, B0),
          ("36.1_timer_face", "TimerFace", B1_TITLE, B1),
          ("36.2_timer_ipsc", "TimerIpsc", B2_TITLE, B2),
          ("36.3_timer_prs", "TimerPrs", B3_TITLE, B3),
          ("36.4_timer_sound", "TimerSound", B4_TITLE, B4),
          ("36.5_timer_settings", "TimerSettings", B5_TITLE, B5),
          ("36.6_timer_companion", "TimerCompanion", B6_TITLE, B6),
          ("36.7_timer_unit", "TimerUnit", B7_TITLE, B7),
          ("36.8_timer_states", "TimerStates", B8_TITLE, B8),
          ("36.9_timer_companion_states", "TimerCompanionStates", B9_TITLE, B9),
          ("36.11_timer_from_unit", "TimerFromUnit", B11_TITLE, B11)]


# ---- the check: the station's, and the round's own ------------------------------------------------------------------
ROUND_JS = """<script>
window.addEventListener('load', () => document.fonts.ready.then(() => new Promise(r => setTimeout(r, 1700))).then(() => {
  const out = [];
  for (const scr of document.querySelectorAll('.rnd')) {
    const b = scr.getBoundingClientRect(), cx = b.left + b.width / 2, cy = b.top + b.height / 2, r = b.width / 2 - 3;
    const hints = scr.dataset.hints || '';
    const bad = (x, y) => {
      const d = Math.hypot(x - cx, y - cy);
      if (d > r) return 'off the round';
      const a = Math.atan2(x - cx, cy - y) * 180 / Math.PI;
      if (d > %HINT% && ((hints.includes('y') && a > -72 && a < -18) || (hints.includes('b') && a > 18 && a < 72)))
        return 'under a button word';
      return '';
    };
    for (const el of scr.querySelectorAll('*')) {
      if (el.closest('svg')) continue;
      const fs = parseFloat(getComputedStyle(el).fontSize) || 0;
      for (const n of el.childNodes) {
        if (n.nodeType !== 3 || !n.textContent.trim()) continue;
        const rg = document.createRange(); rg.selectNodeContents(n);
        for (const q of rg.getClientRects()) {
          const t = q.top + 0.18 * fs, bt = q.bottom - 0.18 * fs;
          const why = [[q.left, t], [q.right, t], [q.left, bt], [q.right, bt]].map(([x, y]) => bad(x, y)).find(Boolean);
          if (why) out.push(why + ': ' + n.textContent.trim().slice(0, 30));
        }
      }
      if (el.style.getPropertyValue('--tap').trim() === '1') {
        const q = el.getBoundingClientRect(), k = (parseFloat(getComputedStyle(el).borderTopLeftRadius) || 0) * 0.3;
        const why = [[q.left + k, q.top + k], [q.right - k, q.top + k], [q.left + k, q.bottom - k],
                     [q.right - k, q.bottom - k]].map(([x, y]) => bad(x, y)).find(Boolean);
        if (why) out.push('target ' + why + ': ' + (el.innerText || '').trim().slice(0, 30));
      }
    }
  }
  const pre = document.createElement('pre'); pre.id = 'round'; pre.textContent = JSON.stringify(out);
  document.body.appendChild(pre);
}));
</script>""".replace("%HINT%", str(HINT_R - 6))


def checks(chrome, html_path):
    import html as html_mod
    import subprocess
    probe = html_path.with_name(html_path.stem + ".probe.html")
    probe.write_text(html_path.read_text(encoding="utf-8").replace("</body>", sb.OVERFLOW_JS + ROUND_JS + "</body>"),
                     encoding="utf-8")
    dom = subprocess.run([chrome, "--headless=new", "--disable-gpu", "--virtual-time-budget=9000",
                          "--allow-file-access-from-files", f"--window-size=1360,{sb.TALLEST}", "--dump-dom",
                          probe.as_uri()], capture_output=True, text=True, encoding="utf-8").stdout
    probe.unlink()
    found = []
    for pid in ("overflow", "round"):
        m = re.search(rf'<pre id="{pid}">(.*?)</pre>', dom, re.S)
        found += json.loads(html_mod.unescape(m.group(1))) if m else [f"({pid} not measured)"]
    return found


EXTRA = ("<style>.sb .rnd{box-shadow:none}.sb td:first-child{color:#161616!important}"
         ".sb .unit .scr{font-family:Montserrat,sans-serif;font-weight:400;box-shadow:0 0 0 3px #c8c8cc}</style>")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--canvas", type=pathlib.Path, help="also write the canvas's .dc.html files here")
    ap.add_argument("--only", help="draw only the boards whose file name starts with this")
    args = ap.parse_args()
    chrome = build.find_chrome()
    build.OUT.mkdir(exist_ok=True)
    sizes = {}
    for file, canvas_name, title_text, make in BOARDS:
        if args.only and not file.startswith(args.only + "_"):
            continue
        sb.SMALL.clear()
        inner = EXTRA + make()
        html = build.OUT / f"{file}.html"
        png = build.OUT / f"{file}.png"
        html.write_text(build.page_html(title_text, sb.page("auto", inner)), encoding="utf-8")
        height = sb.measured(chrome, html, png)
        root = sb.page(f"{height}px", inner)
        html.write_text(build.page_html(title_text, root), encoding="utf-8")
        build.shoot(chrome, html, png, height)
        if args.canvas:
            args.canvas.mkdir(parents=True, exist_ok=True)
            (args.canvas / f"{canvas_name}.dc.html").write_text(build.canvas_html(title_text, root, height),
                                                                encoding="utf-8")
        sizes[file] = height
        over = checks(chrome, html)
        print(file, height, png, f"under {CAP} px: {len(sb.SMALL)}" if sb.SMALL else "",
              f"flags: {len(over)} {over[:8]}" if over else "")
    if args.canvas:
        (args.canvas / "sizes.json").write_text(json.dumps(sizes, indent=1))


if __name__ == "__main__":
    main()
