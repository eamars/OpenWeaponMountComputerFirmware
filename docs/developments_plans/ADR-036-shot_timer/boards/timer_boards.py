"""ADR-036's boards: a shot timer on the M5Stack StopWatch (SKU C152), its round screen drawn at its real size.

    venv/Scripts/python docs/developments_plans/ADR-036-shot_timer/boards/timer_boards.py [--canvas DIR] [--only 36.2]

The frame, the fonts and the board check are the planning station's (ADR-035's station_boards.py): one look across
the station and the timer. Every board here is a proposal, not approved. The screen is AMOLED, so it is black with
light words, as the unit's is; the boards around it are bright, as the station's are."""
import argparse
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
    scr = (f'<div class="scr rnd" data-hints="{marks}" style="position:absolute;left:{BEZEL}px;top:{BEZEL}px;'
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
    inner = (tc(CAP_Y, "IPSC", CAP, CAPTION) + number("0.00") + tc(LINE_Y, "the beep 1 to 4 s after Start", CAP,
                                                                       CAPTION) + pill("IPSC"))
    return device(inner, blue="Start")


def ipsc_standby():
    inner = (tc(R - 40, "Standby", 64, lh=80) + tc(LINE_Y, f"the beep in 1 to 4 s{WORKING}", CAP, CAPTION))
    return device(inner, blue="Cancel")


def ipsc_running(n=9):
    t = IPSC[:n]
    inner = (tc(CAP_Y, f"Listening{WORKING}", CAP, CAPTION) + number(f"{t[-1]:.2f}") +
             tc(LINE_Y, f"{n} shots · split {splits(t)[-1]:.2f}", BODY))
    return device(inner, blue="Stop")


def ipsc_result():
    inner = (tc(CAP_Y, "String 3", CAP, CAPTION) + number(f"{IPSC[-1]:.2f}") +
             tc(LINE_Y, f"{len(IPSC)} shots · first {IPSC[0]:.2f}", BODY) + pill("IPSC"))
    return device(inner, yellow="Review", blue="Start")


def shot_row(i, n, t, split, struck=False):
    y, x, w = row_at(i)
    deco = "text-decoration:line-through;color:#9a9a96;" if struck else ""
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 26px;gap:18px;{deco}">'
             f'<span style="font-size:{CAP}px;color:{CAPTION};width:34px">{n}</span>'
             f'<span style="font-size:{BODY}px;flex:1">{t:.2f}</span>'
             f'<span style="font-size:{CAP}px;color:{CAPTION}">+{split:.2f}</span></div>')
    return tap(x, y, w, ROW_H, inner)


def ipsc_review():
    sp = splits(IPSC)
    rows = "".join(shot_row(i, n + 1, IPSC[n], sp[n]) for i, n in enumerate(range(21, 24)))
    inner = menu_title(f"{len(IPSC)} shots · {IPSC[-1]:.2f}") + rows
    return device(inner, yellow="Back", blue="Start", status="", svg=scroll_mark(21, 3, 24))


def ipsc_shot():
    inner = (menu_title("Shot 24") + tc(112, f"{IPSC[-1]:.2f}", VALUE) + tc(172, "split 0.21", CAP, CAPTION) +
             tap(fit(228)[0], 228, fit(228)[1], ROW_H, centred("Not a shot", BODY, "#fff", "an echo, a neighbour"), GREY))
    return device(inner, yellow="Back", status="")


def ipsc_menu():
    inner = (menu_title("IPSC") + list_row(0, "Start", "Random, 1 to 4 s") + list_row(1, "Par", "Off") +
             list_row(2, "Timer", "Change to PRS"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 4))


def ipsc_start_choice():
    inner = (menu_title("Start") + choice_row(0, "Random", "1 to 4 s after Start", tick=True) +
             choice_row(1, "Fixed", "3 s after Start") + choice_row(2, "On the button", "for practice"))
    return device(inner, yellow="Back", status="")


B1_TITLE = "36.1 The face"
B2_TITLE = "36.2 The IPSC timer"
B3_TITLE = "36.3 The PRS timer"
B4_TITLE = "36.4 The beep and the listening"
B5_TITLE = "36.5 Settings, and when things go wrong"
B0_TITLE = "36.0 The menu tree"

PROPOSAL = sb.tag("Proposal, not approved", 18) if False else (
    '<span style="display:inline-block;margin-left:14px;vertical-align:4px;background:#ffcf4d;color:#161616;'
    'border-radius:8px;padding:2px 10px;font-size:15px;font-weight:600">Proposal, not approved</span>')


def proposal(t, sub):
    return title(t + PROPOSAL, sub)


def cell(dev, name, words, w=600):
    return col(w, dev, f'<div class="h" style="margin-top:16px">{name}</div>', note(words, 6))


def B2():
    return (proposal(B2_TITLE, "The range officer holds the timer behind the shooter. Blue starts, the beep comes "
                               "after a random wait, every shot heard is timed; the last shot is the time. Nothing on "
                               "the screen moves while the shooter runs, but the shot count.") +
            row(cell(ipsc_ready(), "Ready",
                     "The first string of the day: nothing to show but 0.00 and when the beep comes. Blue starts. "
                     "The timer's name at the foot opens what it can change."),
                cell(ipsc_standby(), "Standby",
                     "The officer says Standby as the button is pressed (IPSC 8.3.3). The wait runs (dots, work under "
                     "way); blue cancels it, before the beep only."), gap=80) +
            row(cell(ipsc_running(), "The string",
                     "Each shot heard replaces the time: the latest shot, its count and its split. No running clock: "
                     "it would show a time nobody shot. Blue stops listening."),
                cell(ipsc_result(), "The result",
                     "The last shot is the string's time (IPSC 9.2.1); the count says whether every round was heard, "
                     "the first shot is the draw. Yellow reviews, blue starts the next string."), gap=80) +
            row(cell(ipsc_review(), "Review",
                     "Every shot with its split, newest last, opened at the end. A row opens the shot. Blue still "
                     "starts the next string, from any screen that says so."),
                cell(ipsc_shot(), "A shot",
                     "Not a shot takes an echo or a neighbour's shot out of the string, and the time with it; the row "
                     "stays, struck through, and a tap puts it back. Nothing asks: it can be undone."), gap=80) +
            row(cell(ipsc_menu(), "The menu",
                     "What this timer can change, and the other timer. Three rows a screen, whole rows, the list "
                     "snaps to them (the unit's rules); the arc at 3 o'clock says there is more."),
                cell(ipsc_start_choice(), "A choice",
                     "A full screen of whole rows, the one in use ticked; a tap picks and goes back. Fixed and On the "
                     "button are for practice: a match is random, 1 to 4 s (IPSC 8.3.3)."), gap=80))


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
    inner = (tc(CAP_Y, "Stage time", CAP, CAPTION) + number(mmss(PRS_STAGE)) +
             tc(LINE_Y, "warns at 30 s and 10 s left", CAP, CAPTION) + pill("PRS"))
    return device(inner, blue="Start")


def prs_running(at=43.0):
    left = PRS_STAGE - at
    n, h = prs_counts(at)
    inner = (tc(CAP_Y, "time left", CAP, CAPTION) + number(mmss(left)) +
             tc(LINE_Y, f"{n} shots · {h} hits", BODY))
    return device(inner, yellow="Hit", blue="Stop", status="", svg=time_ring(left, PRS_STAGE))


def prs_last(at=82.0):
    left = PRS_STAGE - at
    n, h = prs_counts(at)
    # the tag behind the figures, which stay where every face has them
    back = box(R - 150, R - 68, 300, 128, "", f"background:{TAG_BG};border-radius:26px")
    inner = (tc(CAP_Y, "time left", CAP, CAPTION) + back + number(mmss(left)) +
             tc(LINE_Y, f"{n} shots · {h} hits", BODY))
    return device(inner, yellow="Hit", blue="Stop", status="", svg=time_ring(left, PRS_STAGE, AMBER))


def prs_time():
    n, h = prs_counts(PRS_STAGE)
    last = [p for p in PRS if p[1] is not None][-1][0]
    inner = (f'<div style="position:absolute;left:0;top:{CAP_Y - 8}px;width:{D}px;text-align:center">'
             f'{tag("Time · 1 shot late")}</div>' + number(str(h)) +
             tc(LINE_Y, f"hits of {n} · last {mmss(last, True)}", BODY) + pill("PRS"))
    return device(inner, yellow="Review", blue="Start")


def prs_shot_row(i, n, t, hit):
    y, x, w = row_at(i)
    if hit is None:
        right = f'<span style="font-size:{CAP}px;color:{AMBER}">late</span>'
    elif hit:
        right = f'<span style="font-size:{BODY}px">Hit{TICK}</span>'
    else:
        right = f'<span style="font-size:{BODY}px;color:{CAPTION}">Miss</span>'
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 26px;gap:16px">'
             f'<span style="font-size:{CAP}px;color:{CAPTION};width:34px">{n}</span>'
             f'<span style="font-size:{BODY}px;flex:1">{mmss(t, True)}</span>{right}</div>')
    return tap(x, y, w, ROW_H, inner)


def prs_review():
    rows = "".join(prs_shot_row(i, n + 1, *PRS[n]) for i, n in enumerate(range(8, 11)))
    n, h = prs_counts(PRS_STAGE)
    inner = menu_title(f"{h} hits of {n}") + rows
    return device(inner, yellow="Back", blue="Start", status="", svg=scroll_mark(8, 3, 11))


def stepper(value, unit_words):
    """The unit's number editor, round: the value big on top, minus and plus side by side under it."""
    minus = tap(R - 130, 214, 120, 104, centred("−", 56))
    plus = tap(R + 10, 214, 120, 104, centred("+", 56))
    return tc(104, value, 84, lh=100) + minus + plus + tc(334, unit_words, CAP, CAPTION)


def prs_time_editor():
    inner = (menu_title("Stage time") + stepper("1:30", "in steps of 15 s; a hold runs") +
             tc(368, "the station's stage: 1:30", CAP, CAPTION))
    return device(inner, yellow="Back", blue="Done", status="")


def prs_menu():
    inner = (menu_title("PRS") + list_row(0, "Stage time", "1:30") + list_row(1, "Start", "Random, 1 to 3 s") +
             list_row(2, "Warnings", "30 s and 10 s left"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 5))


def B3():
    return (proposal(B3_TITLE, "A PRS stage runs against a stage time. The timer counts down where the shooter can "
                               "see it (on the barricade by its magnet, or in the officer's hand), warns before the "
                               "end, and calls the time with a long beep. Yellow marks a hit as the spotter calls it.") +
            row(cell(prs_ready(), "Ready",
                     "The stage time, big: the number every PRS stage brief gives. The officer says Stand by as blue "
                     "is pressed; the beep follows in 1 to 3 s (PRS 3.3.6). The time can come from the station."),
                cell(prs_running(), "The stage",
                     "The ring is the time left, emptying clockwise: read from the corner of the eye, without the "
                     "figures. Shots are counted as heard; yellow marks the latest shot a hit."), gap=80) +
            row(cell(prs_last(), "The last 10 s",
                     "Look here: the figures in a filled yellow tag and the ring in amber, with the beep's warning. "
                     "Never colour alone: the tag is a shape too."),
                cell(prs_time(), "Time",
                     "The long beep, then the hits, the shots and the last shot's time, the tie-break (PRS 3.7.1). "
                     "A shot up to 0.3 s past the time counts (3.3.11); a later one is kept but said apart."), gap=80) +
            row(cell(prs_review(), "Review",
                     "Each shot with its time and its call. A tap on a row turns Hit and Miss, so a call pressed "
                     "late is put right after the stage; late marks a shot after the time. Nothing asks: it can be undone."),
                cell(prs_time_editor(), "The stage time",
                     "The unit's number editor, round: big value, minus and plus of 100 px, a hold runs. Blue keeps "
                     "it; Back leaves it as it was."), gap=80) +
            row(cell(prs_menu(), "The menu",
                     "The same menu as IPSC's, with the PRS timer's own rows; the fourth is Change to IPSC. The "
                     "warnings: 30 s and 10 s, 10 s, or none."),
                col(600, head("HIT, AND A SHOT NOT HEARD"),
                    note("Yellow marks the latest shot that is not yet a hit. With none waiting, it adds a shot the "
                         "timer did not hear and marks it: the spotter's call is the record, the microphone only "
                         "helps."),
                    note("A press is felt (a short buzz) and the count changes on the screen beside the time, so the "
                         "officer sees it took without looking for it.")), gap=80))


# ---- the beep and the listening -------------------------------------------------------------------------------------
# The speaker's level by frequency, as the tone finder would draw it: drawn, not measured.
SWEEP = [(1.0, -11), (1.4, -8), (1.8, -4.5), (2.2, -1.5), (2.5, 0), (2.8, -1), (3.1, -2.5), (3.4, -4.5), (3.8, -7),
         (4.2, -9.5), (4.6, -12), (5.0, -14)]


def sweep_plot(upto=None, pick=None):
    x0, x1, y0, y1 = 96, 370, 136, 300
    pts = [(x0 + (f - 1.0) / 4.0 * (x1 - x0), y0 + (-db) / 16 * (y1 - y0)) for f, db in SWEEP
           if upto is None or f <= upto]
    line = " ".join(f"{x:.0f},{y:.0f}" for x, y in pts)
    base = f'<path d="M{x0} {y1} L{x1} {y1}" stroke="#55555a" stroke-width="2"/>'
    curve = f'<polyline points="{line}" fill="none" stroke="#fff" stroke-width="5" stroke-linejoin="round"/>'
    mark = ""
    if pick:
        x = x0 + (pick - 1.0) / 4.0 * (x1 - x0)
        mark = (f'<path d="M{x:.0f} {y0 - 6} L{x:.0f} {y1}" stroke="{ORANGE}" stroke-width="3" '
                f'stroke-dasharray="6 6"/><circle cx="{x:.0f}" cy="{y0}" r="9" fill="{ORANGE}"/>')
    return base + curve + mark


def sound_page():
    inner = (menu_title("Sound") + list_row(0, "The beep", "2.5 kHz, found") + list_row(1, "Loudness", "Full") +
             choice_row(2, "Find the tone", "the loudest it has"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 4))


def finding():
    inner = (tc(66, f"Finding{WORKING}", CAP, CAPTION) + tc(312, "1 to 5 kHz, heard by its own", CAP, CAPTION) +
             tc(344, "microphone, weighed for muffs", CAP, CAPTION))
    return device(inner, blue="Cancel", status="", svg=sweep_plot(upto=3.1))


def found():
    inner = (menu_title("Found") + tc(312, "2.5 kHz", BODY) + tc(352, "the loudest through muffs", CAP, CAPTION))
    return device(inner, yellow="Back", blue="Use it", status="", svg=sweep_plot(pick=2.5))


def meter(level, peaks, mark, shot=None):
    """What the microphone hears, as a bar: the level now (white), the loudest heard from the other bays (a grey
    mark), this bay's shot (a tall white mark), and the line a shot must pass (orange)."""
    x0, x1, y, h = 103, 363, 120, 40
    fill = x0 + (x1 - x0) * level
    ticks = "".join(f'<path d="M{x0 + (x1 - x0) * p:.0f} {y - 6} L{x0 + (x1 - x0) * p:.0f} {y + h + 6}" '
                    f'stroke="{CAPTION}" stroke-width="4"/>' for p in peaks)
    if shot is not None:
        xs = x0 + (x1 - x0) * shot
        ticks += f'<path d="M{xs:.0f} {y - 12} L{xs:.0f} {y + h + 12}" stroke="#fff" stroke-width="6"/>'
    m = x0 + (x1 - x0) * mark
    return (f'<rect x="{x0}" y="{y}" width="{x1 - x0}" height="{h}" rx="10" fill="#2c2c30"/>'
            f'<rect x="{x0}" y="{y}" width="{max(0, fill - x0):.0f}" height="{h}" rx="10" fill="#8a8a8e"/>{ticks}'
            f'<path d="M{m:.0f} {y - 12} L{m:.0f} {y + h + 12}" stroke="{ORANGE}" stroke-width="5"/>')


def listening_page():
    inner = (tc(66, "what it hears", CAP, CAPTION) + tc(170, "a shot passes the line", CAP, CAPTION) +
             list_row(0, "Sensitivity", "6 of 10", y0=210) + choice_row(1, "From the range", "the bays, then a shot", y0=210))
    return device(inner, yellow="Back", status="", svg=meter(0.18, [0.52, 0.48], 0.66) + scroll_mark(0, 2, 4))


def range_listen():
    inner = (menu_title("From the range") + tc(190, f"Listening to the bays{WORKING}", BODY) +
             tc(238, "keep this bay quiet, 10 s", CAP, CAPTION) + tc(284, "the grey mark: the loudest", CAP, CAPTION) +
             tc(316, "the other bays fired", CAP, CAPTION))
    return device(inner, blue="Cancel", status="", svg=meter(0.31, [0.48], 0.66))


def range_shot():
    inner = (menu_title("From the range") + tc(190, "Now one shot, here", BODY) +
             tc(238, "white: this shot · grey: the bays", CAP, CAPTION) + tc(284, "the line goes between", CAP,
                                                                           CAPTION))
    return device(inner, yellow="Back", blue="Keep", status="", svg=meter(0.0, [0.48], 0.66, shot=0.86))


def cannot_tell():
    inner = (menu_title("From the range") + f'<div style="position:absolute;left:0;top:186px;width:{D}px;'
             f'text-align:center">{tag("Can&#39;t tell them apart")}</div>' +
             tc(238, "the bays are as loud as a shot", CAP, CAPTION) + tc(270, "here: hold it nearer the shooter,", CAP,
                                                                         CAPTION) + tc(302, "within 2 m", CAP, CAPTION))
    return device(inner, yellow="Back", blue="Again", status="", svg=meter(0.0, [0.84], 0.66, shot=0.86))


def B4():
    return (proposal(B4_TITLE, "A timer is its beep and its ear. The beep goes out at the tone this speaker is "
                               "loudest at through earmuffs, found by the timer itself; the microphone is set to hear "
                               "this bay's shots and not the next bay's, from the range itself. The speaker is small: "
                               "its parts' data give about 87 to 90 dB at 30 cm, against 105 to 110 dB for a dedicated "
                               "timer, so it is measured before anything is built.") +
            row(cell(sound_page(), "Sound",
                     "The beep's tone, found, not typed; the loudness (Full, or Half indoors). Test the beep, the "
                     "fourth row, sounds it once."),
                cell(finding(), "Finding the loudest tone",
                     "The speaker sweeps 1 to 5 kHz and the timer's own microphone measures it, about 5 s. A tiny "
                     "speaker is loud only near its resonance; passive muffs cut 4 kHz some 10 dB more than 1 kHz. "
                     "So the curve is the speaker's, weighed by a muff's: what reaches a covered ear."),
                gap=80) +
            row(cell(found(), "Found",
                     "The peak through muffs, found on this unit. Blue uses it; Back keeps the tone there was. "
                     "Drawn here, not measured: the real curve is the first test."),
                cell(listening_page(), "Listening",
                     "What the microphone hears, live: the bar, the last shots as ticks, and the line a shot must "
                     "pass. The sensitivity moves the line; the eye sets it against real shots."), gap=80) +
            row(cell(range_listen(), "Set from the range: the bays",
                     "First the range around: 10 s of the other bays' shots, this bay quiet. The loudest is what the "
                     "timer must not count."),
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
                         "The microphone is not listened to while the timer beeps, so its own beep is never a shot."),
                    note("Sensitivity sets the line; the echo gap (0.08 s, the makers' default) is the fourth row of "
                         "Listening: a sound that soon after a shot is its echo.")), gap=80))


# ---- settings and the edges -------------------------------------------------------------------------------------------

def settings_page():
    inner = (menu_title("Settings") + list_row(0, "Sound") + list_row(1, "Listening") +
             list_row(2, "Station", "Linked"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 6))


def station_page():
    icon = (f'<div style="display:flex;justify-content:center;align-items:center;gap:12px">'
            f'{sb.link_line("Linked", "live")}</div>')
    inner = (menu_title("Station") + f'<div style="position:absolute;left:0;top:100px;width:{D}px">{icon}</div>' +
             tc(150, "each string sent as it ends", CAP, CAPTION) +
             tap(fit(200)[0], 200, fit(200)[1], ROW_H, centred("Forget the station", BODY), DANGER))
    return device(inner, yellow="Back", status="")


def none_heard():
    inner = (tc(CAP_Y, "String 4", CAP, CAPTION) + number("0.00", "#9a9a96") +
             f'<div style="position:absolute;left:0;top:290px;width:{D}px;text-align:center">'
             f'{tag("No shots heard")}</div>' + pill("IPSC"))
    return device(inner, yellow="Listening", blue="Start")


def kept():
    inner = (tc(CAP_Y, "String 3, kept", CAP, CAPTION) + number("8.41") +
             tc(LINE_Y, "12 shots, then a restart", BODY) + pill("IPSC"))
    return device(inner, yellow="Review", blue="Start")


def low_battery():
    inner = (tc(CAP_Y, "String 3", CAP, CAPTION) + number(f"{IPSC[-1]:.2f}") +
             tc(LINE_Y, f"{len(IPSC)} shots · first {IPSC[0]:.2f}", BODY) + pill("IPSC"))
    top = f'<div style="position:absolute;left:0;top:18px;width:{D}px;text-align:center">{tag("9%", BODY)}</div>'
    return device(inner + top, yellow="Review", blue="Start", status="")


def B5():
    return (proposal(B5_TITLE, "Settings are few: the timer is a timer. And the times it would be wrong to trust "
                               "it, drawn so they are seen.") +
            row(cell(settings_page(), "Settings",
                     "Sound, Listening, Station, Screen (brightness, stay on while timing), Power (off after) and "
                     "Version: the timer's own, under the menu of either timer."),
                cell(station_page(), "The station",
                     "The planning station's timer link (35.15): green with waves while strings go. Forget asks "
                     "first; pairing is from the station."), gap=80) +
            row(cell(none_heard(), "No shots heard",
                     "Stopped with nothing heard: the time is greyed and a tag says why. Yellow goes straight to "
                     "Listening, where the bar shows what it does hear."),
                cell(kept(), "Kept across a restart",
                     "The red button is the power manager's: one press restarts the timer. A string is saved shot by "
                     "shot, so a press by mistake loses nothing; the screen says it was kept."), gap=80) +
            row(cell(low_battery(), "Low battery",
                     "The battery's place at the top becomes a tag under 10%. A string never stops for it; the "
                     "timer switches off only between strings."),
                col(600, head("THE BUTTONS, EVERYWHERE"),
                    table(["Screen", "Yellow", "Blue"],
                          [["Ready, a result", "Review", "Start"], ["Standby", "", "Cancel"],
                           ["IPSC string", "", "Stop"], ["PRS stage", "Hit", "Stop"], ["Review", "Back", "Start"],
                           ["Menus", "Back", ""], ["A number, a routine's end", "Back", "Done, Keep, Use it"]],
                          width=600, widths=[260, 160, 180]),
                    note("Blue is always the step forward and yellow the other way; a button with nothing written "
                         "beside it does nothing on that screen.")), gap=80))


# ---- the face ---------------------------------------------------------------------------------------------------------

def zones():
    """The screen's parts: the rim beside each button, the top, the middle, the foot."""
    keep = (f'<circle cx="{R}" cy="{R}" r="{HINT_R - 14}" fill="none" stroke="#5c5c60" stroke-width="2" '
            f'stroke-dasharray="8 8"/>')
    inner = (ipsc_result_inner())
    return device(inner, yellow="Review", blue="Start", svg=keep)


def ipsc_result_inner():
    return (tc(CAP_Y, "String 3", CAP, CAPTION) + number(f"{IPSC[-1]:.2f}") +
            tc(LINE_Y, f"{len(IPSC)} shots · first {IPSC[0]:.2f}", BODY) + pill("IPSC"))


def B1():
    sizes = [["A pixel", "0.095 mm", "1.75 in across, 466 px: 266 ppi"],
             ["A touch target", "at least 100 px", "9.5 mm, the unit's thumb size; rows 300 x 96"],
             ["Captions", "24 px", "2.3 mm: 10' and more at 40 cm"],
             ["Words acted on or warned by", "32 px", "3.0 mm: 16' at 40 cm, the station's rule"],
             ["Every timer's number", "140 px", "13 mm: 22' at 1.5 m, from the rifle; its figures centred on the "
                                                "screen's centre, on every face"]]
    return (proposal(B1_TITLE, "The M5Stack StopWatch: a 52 mm round case, a 1.75 inch AMOLED with touch, a yellow "
                               "and a blue button on its upper rim, the red power button low on the left, a speaker "
                               "and a microphone behind, a magnet in the back. Drawn at the screen's real pixels.") +
            row(cell(zones(), "One face for every timer",
                     "The top: the battery. The middle: the one number that matters, at one size on every timer, its "
                     "figures centred on the screen's centre; a caption over it, one line under it. The foot: "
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
                         "station: a tick for what is chosen, a filled yellow tag for look here, red for what asks "
                         "first, dots for work under way. The buttons' own colours are only beside the buttons."),
                    note("The type is the station's IBM Plex Sans Condensed: its figures are tabular, so a time "
                         "does not jump as it changes, and I, l, 1 and 0, O are told apart.")), gap=80))


# ---- the companion: the shooter's own StopWatch, started by the officer's beep ----------------------------------------
B6_TITLE = "36.6 The companion: started by the officer's beep"
B7_TITLE = "36.7 The unit, started by the companion"
UNIT_NAME = "HUD-1234567"                # placeholders, as the station's boards use
SW_NAME = "Timer-7654321"


def listen_idle():
    inner = (tc(CAP_Y, "The rifle's stage time", CAP, CAPTION) + number("1:30") +
             tc(LINE_Y, "arm it on the rifle", CAP, CAPTION) + pill("Listen"))
    return device(inner, blue="Arm")


def listen_armed():
    inner = (tc(CAP_Y, f"Listening for the beep{WORKING}", CAP, CAPTION) + number("1:30") +
             tc(LINE_Y, "2 far beeps passed by", CAP, CAPTION) + pill("Listen"))
    return device(inner, blue="Start")


def listen_running(at=38.0):
    left = PRS_STAGE - at
    n = sum(1 for t, h in PRS if t <= at and h is not None)
    inner = (tc(CAP_Y, "the beep heard", CAP, CAPTION) + number(mmss(left)) + tc(LINE_Y, f"{n} shots", BODY))
    return device(inner, blue="Stop", status="", svg=time_ring(left, PRS_STAGE))


def listen_time():
    shots = [t for t, h in PRS if h is not None]
    inner = (tc(CAP_Y, "Time · seconds to spare", CAP, CAPTION) + number(f"{PRS_STAGE - shots[-1]:.1f}") +
             tc(LINE_Y, f"{len(shots)} shots · the last {mmss(shots[-1], True)}", BODY) + pill("Listen"))
    return device(inner, yellow="Review", blue="Arm")


def listen_menu():
    inner = (menu_title("Listen") + list_row(0, "The officer's beep", "1.5 kHz, learned") +
             list_row(1, "The rifle's unit", UNIT_NAME) + list_row(2, "Timer", "Change to PRS"))
    return device(inner, yellow="Back", status="", svg=scroll_mark(0, 3, 4))


def learn_beep():
    inner = (menu_title("The officer's beep") + tc(190, "Heard: 1.5 kHz", BODY) +
             tc(238, "white: the beep · grey: far beeps", CAP, CAPTION) + tc(284, "it starts on this tone, as loud",
                                                                          CAP, CAPTION))
    return device(inner, yellow="Back", blue="Keep", status="", svg=meter(0.0, [0.42], 0.62, shot=0.9))


def pick_unit():
    inner = (menu_title("Your rifle's unit") + choice_row(0, UNIT_NAME, "the nearest") +
             choice_row(1, "HUD-2345678", "farther") + choice_row(2, "HUD-3456789", "farther still"))
    return device(inner, yellow="Back", status="")


def B6():
    return (proposal(B6_TITLE, "The shooter's own StopWatch, on the bag or the barricade by its magnet. It listens for "
                               "the officer's beep, whatever timer the officer uses, starts the rifle's unit on it and "
                               "keeps the shooter's own shots. The officer's timer stays the official one.") +
            row(cell(listen_idle(), "Listen, between stages",
                     "A third timer on the face, beside IPSC and PRS. Its stage time is the rifle's: arming the "
                     "timer on the unit arms this too, so the shooter's hands stay where they are now."),
                cell(listen_armed(), "Armed: listening",
                     "It waits for the learned beep, as loud as the officer's beside the shooter; a beep from "
                     "another bay is quieter, and passes by, counted so it is seen. Blue starts both by hand."),
                gap=80) +
            row(cell(listen_running(), "Heard: the stage runs",
                     "The beep starts this countdown and the unit's together, back-dated by the moment it took to "
                     "know the beep. Nothing to press while shooting; its own shots are counted."),
                cell(listen_time(), "Time",
                     "The time to spare, big: the pace the shooter learns from; under it the shots and the last "
                     "shot's time from the beep. "
                     "Review has every shot and split; with the station linked the run goes to it."), gap=80) +
            row(cell(learn_beep(), "The officer's beep, learned",
                     "Once a match: the officer sounds the timer beside it. Its tone and its loudness are kept; the "
                     "far beeps heard meanwhile are the grey mark. Common timers beep near 1.5 kHz."),
                cell(pick_unit(), "Your rifle's unit",
                     "Paired once, from the StopWatch: the units in reach, nearest first, by the name on the unit's "
                     "Wi-Fi page. The unit asks before it takes the link (36.7)."), gap=80) +
            row(cell(listen_menu(), "The menu",
                     "Listen's own rows: the beep learned, the unit paired, and the other timers."),
                col(600, head("A STAGE, WITH THE COMPANION"),
                    note("<b>Make ready:</b> tap the preset on the unit, as now. The unit is armed, and tells the "
                         "StopWatch the stage time; the StopWatch listens."),
                    note("<b>Stand by, the beep:</b> the StopWatch hears it and starts the unit. If it missed it, a "
                         "tap on the unit starts it, as now, and the StopWatch follows the unit."),
                    note("<b>A beep from the next bay</b> is quieter than the officer's beside you and passes by. If "
                         "one did start it, holding the unit's bar arms it again, as now."),
                    note("<b>The link:</b> the StopWatch connects to the unit's Bluetooth service, as the Kestrel and "
                         "the station do, only while the unit's timer is armed or running.")), gap=80))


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
                            ("StopWatch", "Linked")])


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
    return (proposal(B7_TITLE, "The unit's stage timer as it is (board 3.5 of the manual), with one more way to "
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
                         "once, as a phone does, so nobody's timer can start yours unasked."),
                    note("Its own ADR, after ADR-036: the unit's Bluetooth service gains the timer's state (armed, "
                         "the stage time) and its start; measured first: two links at once, and the memory they "
                         "take.")), gap=48))


# ---- the menu tree ----------------------------------------------------------------------------------------------------
tn, tch, ttree = sb.tn, sb.tch, sb.ttree

IPSC_TREE = ttree(
    "IPSC",
    tn("Ready · the result", tch(note="the last shot's time, the count, the first shot"), k="root", board="36.2"),
    tn("Start (blue)", "",
       tn("Standby", tch(note="the random wait; Cancel (blue) before the beep")),
       tn("The string", tch(note="each shot heard: its time, the count, the split; Stop (blue)")), k="page"),
    tn("Review (yellow)", tch(note="every shot and its split"),
       tn("A shot", tch(note="Not a shot · Put back"), k="page"), k="page"),
    tn("The menu (the name at the foot)", "",
       tn("Start", tch("Random 1 to 4 s", "Fixed, 3 s", "On the button", d="Random 1 to 4 s"), k="page"),
       tn("Par", tch("Off", "a time", d="Off", note="a beep at each par, for practice")),
       tn("Timer", tch(note="change to PRS")),
       tn("Settings", tch(note="the timer's own; below")), k="page"))

PRS_TREE = ttree(
    "PRS",
    tn("Ready · the result", tch(note="the stage time; after: hits of shots, the last shot's time"), k="root",
       board="36.3"),
    tn("Start (blue)", "",
       tn("The stage", tch(note="the time left, a ring; shots and hits; Hit (yellow), Stop (blue)")),
       tn("The last 10 s", tch(note="the time in a tag"), cond=True),
       tn("Time", tch(note="the long beep; shots after it said apart")), k="page"),
    tn("Review (yellow)", tch(note="each shot, its time, Hit or Miss: a tap turns it"), k="page"),
    tn("The menu (the name at the foot)", "",
       tn("Stage time", tch(note="the number editor; or from the station, with the stage"), k="page"),
       tn("Start", tch("Random 1 to 3 s", "On the button", d="Random 1 to 3 s")),
       tn("Warnings", tch("30 s and 10 s", "10 s", "None", d="30 s and 10 s")),
       tn("Timer", tch(note="change to IPSC")),
       tn("Settings"), k="page"))

LISTEN_TREE = ttree(
    "Listen",
    tn("Between stages", tch(note="the rifle's stage time; Arm (blue)"), k="root", board="36.6"),
    tn("Armed: listening", tch(note="armed on the unit or by blue; far beeps passed by, counted; Start (blue) by hand"),
       tn("The stage", tch(note="started by the beep, with the unit; its own shots; Stop (blue)")),
       tn("Time", tch(note="the beep to the last shot, the time to spare")), k="page"),
    tn("Review (yellow)", tch(note="every shot and split"), k="page"),
    tn("The menu (the name at the foot)", "",
       tn("The officer's beep", tch(note="Learn: the officer sounds it beside it; Keep"), k="page"),
       tn("The rifle's unit", tch(note="the units in reach, nearest first"), k="page"),
       tn("Timer", tch(note="change to IPSC or PRS")), k="page"))

UNIT_TREE = ttree(
    "On the unit",
    tn("The band", tch(note="the StopWatch beside the timer's time: orange, or grey and slashed"), board="36.7"),
    tn("Settings › Stage › StopWatch", tch(note="while one is linked"),
       tn("Start timer on its beep", tch("On", "Off", d="On")),
       tn("Its name", k="info"),
       tn("Forget the StopWatch", tch(note="asks first"), k="reset"), k="page", cond=True, board="36.7"),
    tn("Link this StopWatch?", tch("Link", "Not now", note="once, the first time"), cond=True))

TIMER_SETTINGS_TREE = ttree(
    "Settings",
    tn("Sound", "",
       tn("The beep", tch(note="the tone found")),
       tn("Loudness", tch("Full", "Half", d="Full")),
       tn("Find the tone", tch(note="a sweep, heard by its own microphone, weighed for earmuffs; Use it · Back"),
          k="page"),
       tn("Test the beep"), k="page", board="36.4"),
    tn("Listening", "",
       tn("What it hears", tch(note="the bar, the last shots, the line"), k="info"),
       tn("Sensitivity", tch(note="1 to 10; moves the line")),
       tn("From the range", tch(note="the bays, 10 s; then one shot here; Keep, or Can't tell them apart"),
          k="page"),
       tn("Echo gap", tch(note="0.08 s")), k="page",
       board="36.4"),
    tn("Station", tch(note="the link's state"),
       tn("Forget the station", tch(note="asks first"), k="reset"), k="page", board="36.5"),
    tn("Screen", tch(note="Brightness; Stay on while timing")),
    tn("Power", tch(note="Off after: 10 min · 30 min · Never")),
    tn("Version", tch(note="and Check for an update")), board="36.5")

TIMER_LATER = ttree(
    "Not drawn yet",
    tn("Steel Challenge, IDPA, USPSA", tch(note="their own timers: the same face"), k="later"),
    tn("Par drills for practice", tch(note="a start, pars, repeats"), k="later"),
    tn("The hit factor on the timer", tch(note="the station scores it today (35.15)"), k="later"),
    tn("Hits heard", tch(note="steel's ring, timed by its range: a probe first"), k="later"),
    tn("The squad from the station", tch(note="who shoots next, on the face"), k="later"),
    tn("Past strings", tch(note="the last 50, compared side by side"), k="later"),
    tn("The walkthrough", tch(note="a countdown that counts no shots"), k="later"))

TREE_LEGEND = sb.TREE_LEGEND.replace("35.n", "36.n").replace(
    '<span><b style="border:1.5px dashed #6e6e73;border-radius:6px;padding:0 6px">Dashed box</b>: a '
    'proposal, not approved</span>', "")


def B0():
    return (sb.TREE_CSS + proposal(B0_TITLE, "Three timers on one face: IPSC and PRS for the officer, Listen for "
                                             "the shooter; each has a menu at the foot of its screen, and the "
                                             "timer's own settings under it. A run is worked "
                                             "on the two buttons alone. Every change is kept the moment it is made.") +
            row(col(1264, TREE_LEGEND), top=20) +
            row(col(620, IPSC_TREE, '<div style="height:22px"></div>', PRS_TREE, '<div style="height:22px"></div>',
                    LISTEN_TREE),
                col(620, TIMER_SETTINGS_TREE, '<div style="height:22px"></div>', UNIT_TREE,
                    '<div style="height:22px"></div>', TIMER_LATER), top=24) +
            row(col(400, head("A TIMER, A FACE"),
                    note("Each discipline is a timer: its start, what it counts, what it shows big. They share "
                         "the face, the buttons and the settings, so a new one (Steel Challenge, IDPA) is a few "
                         "rows, not a new device.")),
                col(400, head("THE BUTTONS"),
                    note("Blue is the step forward: Start, Stop, Done. Yellow the other way: Review, Back, and Hit "
                         "while a PRS stage runs. The board 36.5 table has every screen.")),
                col(400, head("WITH THE STATION"),
                    note("Paired, the timer is the station's timer (35.15): each run goes to the station as it "
                         "ends, and the station's stage gives the PRS stage time.")), gap=40))


BOARDS = [("36.0_timer_tree", "TimerTree", B0_TITLE, B0),
          ("36.1_timer_face", "TimerFace", B1_TITLE, B1),
          ("36.2_timer_ipsc", "TimerIpsc", B2_TITLE, B2),
          ("36.3_timer_prs", "TimerPrs", B3_TITLE, B3),
          ("36.4_timer_sound", "TimerSound", B4_TITLE, B4),
          ("36.5_timer_settings", "TimerSettings", B5_TITLE, B5),
          ("36.6_timer_companion", "TimerCompanion", B6_TITLE, B6),
          ("36.7_timer_unit", "TimerUnit", B7_TITLE, B7)]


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
