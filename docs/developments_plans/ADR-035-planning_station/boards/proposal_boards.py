"""ADR-035's proposal boards: the station's pages the owner asked to see mapped (2026-12-18), drawn with the same kit
as the agreed boards (station_boards.py) and marked as proposals until the owner approves them.

Drawn by station_boards.py, which lists these boards after its own; not run by itself."""
import math
import pathlib
import station_boards as kit
from layout import col, head, note, row, table, title
from station_boards import (BODY, CAP, CAPTION, CURRENT, CW, EDGE, GAP, ORANGE, VALUE, X0, action, back, box, card,
                            centred, choice, key_strip, page_title, rail, screen, stacked, tag)


def proposal(text, sub):
    """A board's title, marked a proposal: drawn for the owner to judge, not yet approved."""
    mark = ('<span style="display:inline-block;margin-left:16px;padding:2px 12px;border-radius:8px;background:#ffcf4d;'
            'color:#161616;font-size:18px;font-weight:600;vertical-align:4px">Proposal, not approved</span>')
    return title(text + mark, sub)


def built(text, sub):
    """A board's title, marked as built: on the station for the owner to try without being shown, then to approve."""
    mark = ('<span style="display:inline-block;margin-left:16px;padding:2px 12px;border-radius:8px;background:#cfe8cf;'
            'color:#161616;font-size:18px;font-weight:600;vertical-align:4px">Built, to be tried</span>')
    return title(text + mark, sub)


def say(x, y, w, h, words):
    """A line or two of caption words on a page, wrapped: information, so no fill."""
    return box(x, y, w, h, f'<div style="height:100%;display:flex;align-items:center;font-size:{CAP}px;'
                           f'line-height:30px;color:{CAPTION}">{words}</div>')


PRACTICE = [("T1", 100, None, None, None), ("T2", 150, None, None, None)]


BAY_W, BAY_D = 24, 15.5                 # the drawing's width: the bay and its side targets' numbers
WALLS = [((-5, 2), (-5, 9)), ((5, 2), (5, 9)), ((-2, 7), (2, 7))]
FAULT = [((-8, 0), (-8, 11)), ((-8, 11), (8, 11)), ((8, 11), (8, 0))]
TARGETS = {"T1": (-1.5, 13.6), "T2": (1.5, 13.6), "T3": (-9.8, 9), "T4": (-9.8, 5.8), "T5": (-9.8, 2.6),
           "T6": (-5, 14), "T7": (0, 15.2), "T8": (5, 14), "PL1": (-2.6, 12.2), "PL2": (2.6, 12.2),
           "T9": (9.8, 9), "T10": (9.8, 5.8), "T11": (9.8, 2.6)}
NO_SHOOT = {"NS1": (-9.8, 7.4), "NS2": (9.8, 4.2)}
ROUTE = [("1", (0, 1), ["T1", "T2"]), ("2", (-6.5, 5.5), ["T3", "T4", "T5"]),
         ("3", (0, 9.4), ["T6", "T7", "T8", "PL1", "PL2"]), ("4", (6.5, 5.5), ["T9", "T10", "T11"])]


def shots(tid):
    return 1 if tid.startswith("PL") else 2


def bay(w, h, route=ROUTE, here=None, numbers=True, ringed=()):
    """The bay from above, the start at the bottom: walls, the fault line, the targets, and the shooter's positions in
    order joined by the way between them. Black and grey only: orange in a picture is the wind."""
    s = min((w - 40) / BAY_W, (h - 60) / BAY_D)
    ox, oy = w / 2, h - 30 - (h - 60 - BAY_D * s) / 2
    pt = lambda p_: (ox + p_[0] * s, oy - p_[1] * s)
    out = []
    for a_, b_ in FAULT:
        (x1, y1), (x2, y2) = pt(a_), pt(b_)
        out.append(f'<line x1="{x1:.0f}" y1="{y1:.0f}" x2="{x2:.0f}" y2="{y2:.0f}" stroke="#757575" stroke-width="4" '
                   f'stroke-dasharray="14 8"></line>')
    for a_, b_ in WALLS:
        (x1, y1), (x2, y2) = pt(a_), pt(b_)
        out.append(f'<line x1="{x1:.0f}" y1="{y1:.0f}" x2="{x2:.0f}" y2="{y2:.0f}" stroke="#bdbdbd" stroke-width="10" '
                   f'stroke-linecap="round"></line>')
    if route:
        path = " ".join(f"{'M' if i == 0 else 'L'}{pt(p_)[0]:.0f} {pt(p_)[1]:.0f}" for i, (_, p_, _) in enumerate(route))
        out.append(f'<path d="{path}" fill="none" stroke="#fff" stroke-width="4" stroke-dasharray="2 10" '
                   f'stroke-linecap="round"></path>')
    for tid, p_ in TARGETS.items():
        x, y = pt(p_)
        if tid.startswith("PL"):
            out.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="11" fill="#fff"></circle>')
        else:
            out.append(f'<rect x="{x - 10:.0f}" y="{y - 14:.0f}" width="20" height="28" rx="5" fill="#fff"></rect>')
        if numbers:
            side = -1 if p_[0] < -8 else 1 if p_[0] > 8 else 0
            lx, ly = ((x - 18, y + 8) if side < 0 else (x + 18, y + 8) if side > 0 else
                      (x, y + 38) if tid.startswith("PL") else (x, y - 20))
            anchor = "end" if side < 0 else "start" if side > 0 else "middle"
            out.append(f'<text x="{lx:.0f}" y="{ly:.0f}" text-anchor="{anchor}" font-size="24" fill="#bdbdbd">'
                       f'{tid[1:] if tid.startswith("T") else tid}</text>')
    for tid, p_ in NO_SHOOT.items():
        x, y = pt(p_)
        out.append(f'<rect x="{x - 10:.0f}" y="{y - 14:.0f}" width="20" height="28" rx="5" fill="none" stroke="#fff" '
                   f'stroke-width="3"></rect>')
    for tid in ringed:
        x, y = pt(TARGETS[tid])
        out.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="24" fill="none" stroke="{ORANGE}" stroke-width="5"></circle>')
    for n, p_, _ in route or []:
        x, y = pt(p_)
        fill = ORANGE if n == here else "#fff"
        out.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="20" fill="{fill}" stroke="#fff" stroke-width="3"></circle>'
                   f'<text x="{x:.0f}" y="{y + 9:.0f}" text-anchor="middle" font-size="26" font-weight="600" '
                   f'fill="{"#fffffe" if n == here else "#121214"}">{n}</text>')
    return f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" style="display:block">{"".join(out)}</svg>'


# ---- 35.14 an IPSC stage: the agent's plans -------------------------------------------------------------------------

MAG = 15                                 # the drawn gun: Production, 15 rounds a magazine
PLACES = {"1": "Start box", "2": "Left port", "3": "Centre", "4": "Right end"}
ROUTE_B = [ROUTE[0], ROUTE[3], ROUTE[2], ROUTE[1]]
PLANS = [("A", "Left first", ROUTE, "about 16.2 s", "The run from 3 to 4 is open ground: the fastest move "
          "on the stage comes last, when there is nothing left to reload."),
         ("B", "Right first", ROUTE_B, "about 16.8 s", "Ends at the left port, nearest the way out; the long "
          "run comes early, with a reload on it.")]


def reloads(route):
    """Where the magazine runs short: a reload on the way to the position whose shots it can't hold."""
    left, out = MAG, {}
    for n, _, ts in route:
        need = sum(shots(t) for t in ts)
        if need > left:
            out[n], left = True, MAG
        left -= need
    return out


SQUAD = [("Alex", "88.15 s • 7 of 10", "done"), ("Sam", "up next", "next"), ("Jo", "", ""), ("Me", "after Jo", "")]
ALEX = [3.21, 11.4, 19.8, 27.2, 38.9, 47.5, 58.1, 66.0, 79.6, 88.15]      # each shot's time, from the start signal


def shot_strip(w, h, times, end=120):
    """A run along its par: a tick for each shot the timer heard, the time running left to right."""
    s = (w - 40) / end
    ticks = "".join(f'<line x1="{20 + t * s:.0f}" y1="{h / 2 - 22:.0f}" x2="{20 + t * s:.0f}" y2="{h / 2 + 22:.0f}" '
                    f'stroke="#fff" stroke-width="5" stroke-linecap="round"></line>' for t in times)
    marks = "".join(f'<text x="{20 + m * s:.0f}" y="{h - 6:.0f}" text-anchor="{a_}" font-size="24" '
                    f'fill="#bdbdbd">{m} s</text>' for m, a_ in ((0, "start"), (end // 2, "middle"), (end, "end")))
    return (f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" style="display:block">'
            f'<line x1="20" y1="{h / 2:.0f}" x2="{w - 20}" y2="{h / 2:.0f}" stroke="#757575" stroke-width="3"></line>'
            f'{ticks}{marks}</svg>')


ZONES = [("A", 19), ("C", 3), ("D", 1), ("Miss", 1), ("No-shoot", 0), ("Procedural", 0)]


CALLS = [("T1", 53, "Hit", None), ("T2", 75, "Hit", None), ("T3", 98, "Low", "0.1"), ("T4", 125, "Hit", None),
         ("T5", 160, "Low", "0.2")]
# the match's calls: range m, vertical miss in mil (0 a hit), as the spotter called them over four stages
MATCH_CALLS = [(53, 0), (60, 0), (75, 0), (82, 0.0), (98, -0.1), (104, 0), (113, 0), (125, 0), (131, -0.1), (150, -0.15),
               (160, -0.2), (172, -0.2), (185, -0.25), (196, -0.3), (210, -0.35)]


def calls_chart(w, h, calls=MATCH_CALLS):
    """The match's calls: range across, the miss up and down in mil, a hit on the line; and the line through them."""
    x0, x1, y0 = 70, w - 24, h / 2 - 10
    sx, sy = (x1 - x0) / 200, (h / 2 - 40) / 0.5
    X = lambda r: x0 + (r - 25) * sx
    out = [f'<line x1="{x0}" y1="{y0:.0f}" x2="{x1}" y2="{y0:.0f}" stroke="#757575" stroke-width="3"></line>']
    for v, lab in ((0.4, "0.4 high"), (-0.4, "0.4 low")):
        y = y0 - v * sy
        out.append(f'<line x1="{x0}" y1="{y:.0f}" x2="{x1}" y2="{y:.0f}" stroke="#303033" stroke-width="2"></line>'
                   f'<text x="{x0 + 6}" y="{y - 8:.0f}" font-size="24" fill="#bdbdbd">{lab}</text>')
    for r in (50, 100, 150, 200):
        out.append(f'<text x="{X(r):.0f}" y="{h - 8}" text-anchor="middle" font-size="24" fill="#bdbdbd">{r} m</text>')
    for r, v in calls:
        out.append(f'<circle cx="{X(r):.0f}" cy="{y0 - v * sy:.0f}" r="9" fill="#fff"></circle>')
    out.append(f'<path d="M{X(50):.0f} {y0:.0f} Q{X(140):.0f} {y0:.0f} {X(215):.0f} {y0 + 0.36 * sy:.0f}" fill="none" '
               f'stroke="{ORANGE}" stroke-width="4"></path>')
    return f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" style="display:block">{"".join(out)}</svg>'


SHOT = [("1", "Log", "08:12", "1.6 / 2.4 from 3:00", "8 of 10"), ("2", "Rungs", "08:31", "2.0 / 3.0 from 3:00", "9 of 10"),
        ("3", "Prone", "08:55", "2.4 / 3.5 from 2:30", "6 of 10"), ("4", "Port holes", "09:20", "2.0 / 3.5 from 3:00",
                                                                     "7 of 10")]


# The frame (35.18, redrawn 2026-12-22 without the rail): the top row (Back, the title, the status) and the content;
# a page's actions in a row at the content's foot.
CONTENT_X, CONTENT_Y, CONTENT_W, CONTENT_H = 16, 16, 1248, 688
TITLE_H, BACK_W = 96, 96                 # the top row: Back, the page's title, its status
BODY_Y = CONTENT_Y + TITLE_H + 16        # under it, everything the page shows: 1248 x 576
BODY_H = CONTENT_Y + CONTENT_H - BODY_Y
STATUS_COL, STATUS_LINE = 184, 44        # a status line: its icon and word; two to a column from the row's right end
TITLE_X = CONTENT_X + BACK_W + 16
TITLE_W = CONTENT_X + CONTENT_W - 2 * STATUS_COL - 16 - TITLE_X   # to the status, as a page's two columns of it
ACT_W, ACT_H, ACTIONS = 300, 96, 4       # a page's actions: a row at the content's foot, from its right end
ACT_Y = BODY_Y + BODY_H - ACT_H
BODY_ACT_H = ACT_Y - 16 - BODY_Y         # the content above the actions: 1248 x 464
STATUS_ROWS = 6
assert TITLE_W == 752 and ACT_Y == 608 and BODY_ACT_H == 464

FRAME_PLACES = [("Back", f"{BACK_W} × {TITLE_H}", "To the page before; Esc too. The first page has none, and no "
                                                   "title either."),
                ("Title", f"to the status × {TITLE_H}", f"The page's name: one line at 32 px, from Back to the "
                                                         f"status: {TITLE_W} wide beside two columns of it, "
                                                         f"{TITLE_W - STATUS_COL} beside three."),
                (f"Status 1 to {STATUS_ROWS}", f"{STATUS_COL - 16} × 36", "One link (the rifle's unit, the Kestrel, "
                 "the timer) or the battery: its icon and words at 24 px; at the row's right end, two to a column, "
                 "the battery first."),
                ("Content", f"{CONTENT_W} × {BODY_H}", "Everything the page shows."),
                (f"Action 1 to {ACTIONS}", f"{ACT_W} × {ACT_H}", "What the page's content offers, in a row at its "
                 "foot from the right end, in the order the page is worked; the content above it is "
                 f"{CONTENT_W} × {BODY_ACT_H}. No main action: Enter presses what is ringed, and a page opens with "
                 "its next step ringed. A verb at 32 px, a second line at 24 px; never an on/off switch, which is a "
                 "choice of two in the content."),
                ("Background", "1280 × 720", "One picture under the whole screen behind a thick wash: the page's "
                 "text and parts sit on it. No box marks the content off."),
                ("Her band", f"1280 × {kit.BAND_H}", "The girls' skins only: her world in landscape behind the top "
                 "row, coming in after the title, which stands on the page; her face between it and the status. Standard's row is plain."),
                ("A picture", "its place", "On a lighter shade of the background, never a white box."),
                ("Floating", "a dialog, a keypad, a list", "Glass over the page.")]
FIRST_PLACES = [("Top row", "the status only", "The first page has no Back and no title."),
                ("Place 1 to 8", f"{(CONTENT_W - 48) // 4} × {(BODY_H - 16) // 2}",
                 "A place to go (targets, the weather, the rifles, settings): its icon and name at 32 px. A page "
                 "is at most four steps from here; one that sets a thing and goes back (Aim, North) a fifth.")]


def slot(x, y, w, h, words="", style=""):
    """A placeholder: a place in the frame, its name and size written in it; in her skin, on her paper in the row."""
    return box(x, y, w, h, f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;'
                           f'justify-content:center;font-size:{CAP}px;line-height:28px;color:{CAPTION}">{words}</div>',
               f"border:2px dashed #757575;border-radius:22px;box-sizing:border-box;"
               f"{f'background:{kit.paper(0.8)};' if kit.SKIN != 'standard' and y < BODY_Y else ''}{style}")


def act_x(i, n):
    """The ith of a page's n actions, from the left: the row ends at the content's right edge."""
    return CONTENT_X + CONTENT_W - (n - i) * ACT_W - (n - 1 - i) * 16


def action_slots(words):
    return "".join(slot(act_x(i, len(words)), ACT_Y, ACT_W, ACT_H, f"{w}<br>{ACT_W} × {ACT_H}")
                   for i, w in enumerate(words))


def title_line(back=True, status=STATUS_ROWS):
    """Back, and the title from it to the status: as wide as the status leaves (752 with two columns of it)."""
    if not back:
        return ""                                            # the first page: no Back, no title
    w = CONTENT_X + CONTENT_W - -(-status // 2) * STATUS_COL - 16 - TITLE_X
    return (slot(CONTENT_X, CONTENT_Y, BACK_W, TITLE_H, f"Back<br>{BACK_W} × {TITLE_H}") +
            slot(TITLE_X, CONTENT_Y, w, TITLE_H, f"Title  ·  {w} × {TITLE_H}, to the status", "border-style:dotted"))


def status_rows(n=4):
    """The status places at the row's right end, two to a column, Status 1 (the battery) first."""
    cols = -(-n // 2)
    out = kit.veil(CONTENT_X + CONTENT_W - cols * STATUS_COL + 4, CONTENT_Y, cols * STATUS_COL - 4, TITLE_H)
    for i in range(n):
        x = CONTENT_X + CONTENT_W - (i // 2 + 1) * STATUS_COL + 16
        out += slot(x, CONTENT_Y + 8 + (i % 2) * STATUS_LINE, STATUS_COL - 16, 36,
                    f"Status {i + 1}", "border-radius:10px;border-width:1px")
    return out


def frame_parts(content_words=True, actions=(), back=True, body=None, status=4):
    """The frame's places: the status as most pages have it, two columns (four places); six at most."""
    h = BODY_ACT_H if actions else BODY_H
    content = body if body is not None else slot(CONTENT_X, BODY_Y, CONTENT_W, h,
                                                 f"Content<br>{CONTENT_W} × {h}" if content_words else "")
    return status_rows(status) + title_line(back, status) + content + action_slots(actions)


def first_page_screen():
    w, h = (CONTENT_W - 48) // 4, (BODY_H - 16) // 2
    places = "".join(slot(CONTENT_X + c * (w + 16), BODY_Y + r * (h + 16), w, h, f"Place {r * 4 + c + 1}<br>{w} × {h}")
                     for r in range(2) for c in range(4))
    return screen(frame_parts(back=False, body=places))


def frame_screen():
    return screen(frame_parts(status=STATUS_ROWS))


def frame_actions_screen():
    return screen(frame_parts(actions=[f"Action {i + 1}" for i in range(ACTIONS)]))


def places_rows(places):
    cell = "padding:8px 16px 8px 0;border-bottom:1px solid #d8d8dc;vertical-align:top;font-size:15px;color:#2a2a2e"
    rows = "".join(f'<tr><td style="{cell};width:160px"><b>{n}</b></td><td style="{cell};width:120px">{size}</td>'
                   f'<td style="{cell}">{what}</td></tr>' for n, size, what in places)
    return f'<table style="width:1280px;border-collapse:collapse;font-family:Inter,sans-serif">{rows}</table>'


def in_skin(name, make):
    """A screen drawn in her skin, on a board drawn in Standard: her band's picture with it, which only her editions'
    pages carry."""
    worn = kit.SKIN
    kit.set_skin(name)
    try:
        return kit.art_style() + kit.skinned(make())
    finally:
        kit.set_skin(worn)


# ---- 35.18, the frame of a question -------------------------------------------------------------------------------------
# The same frame: the content is the question, its answers the actions at its foot.

QUESTION_H = 112                         # the question: two lines at 32 px at most
DETAIL_Y = BODY_Y + QUESTION_H + 16      # under it, what each answer does
DETAIL_H = BODY_Y + BODY_ACT_H - DETAIL_Y

QUESTION_PLACES = [(f"Answer 1 to {ACTIONS}", f"{ACT_W} × {ACT_H}",
                    "One answer: its words at 32 px, a second line at 24 px, as a page's actions."),
                   ("Back, title, status", "as every page", "Back leaves the question unanswered, as Esc does."),
                   ("Question", f"{CONTENT_W} × {QUESTION_H}", "The question: at most two lines at 32 px."),
                   ("What it does", f"{CONTENT_W} × {DETAIL_H}", "What the answers change: lines at 24 px.")]


def question_screen():
    content = (slot(CONTENT_X, BODY_Y, CONTENT_W, QUESTION_H, f"Question<br>{CONTENT_W} × {QUESTION_H}") +
               slot(CONTENT_X, DETAIL_Y, CONTENT_W, DETAIL_H, f"What it does<br>{CONTENT_W} × {DETAIL_H}"))
    return screen(frame_parts(actions=[f"Answer {i + 1}" for i in range(ACTIONS)], body=content))


def question_table():
    return places_rows(QUESTION_PLACES)


# ---- 35.18, the frame of an action that can't be undone: a dialog over the page, the page blurred behind it --------

DIALOG_W, DIALOG_H = 640, 400
DIALOG_X, DIALOG_Y = (1280 - DIALOG_W) // 2, (720 - DIALOG_H) // 2
D_PAD, D_TITLE_H, D_DETAIL_H, D_BUTTON_H = 16, 80, 160, 96
D_BUTTON_W = (DIALOG_W - 3 * D_PAD) // 2                  # the two buttons the same size: 296
D_PLAIN_H = 3 * D_PAD + D_TITLE_H + D_BUTTON_H            # a question that is all in its title
assert 4 * D_PAD + D_TITLE_H + D_DETAIL_H + D_BUTTON_H == DIALOG_H

DIALOG_PLACES = [("Dialog", f"{DIALOG_W} × {DIALOG_H}", "In the middle of the screen, over the page; the page "
                                                         "behind it blurred, and nothing on it reacts."),
                 ("Title", f"{DIALOG_W - 2 * D_PAD} × {D_TITLE_H}", "What will be done: at most two lines at 32 px."),
                 ("What is lost", f"{DIALOG_W - 2 * D_PAD} × {D_DETAIL_H}", "Only what the title does not already say: lines "
                                                                       f"at 24 px. Without it the dialog is {D_PLAIN_H} high."),
                 ("Cancel", f"{D_BUTTON_W} × {D_BUTTON_H}", "Leaves everything as it was."),
                 ("Confirm", f"{D_BUTTON_W} × {D_BUTTON_H}", "Red, the same size as Cancel: does it, for good.")]


def ask(title, confirm, lost=""):
    """The dialog itself: its title, what is lost if the title does not say it, Cancel and the red Confirm."""
    w, h = DIALOG_W - 2 * D_PAD, DIALOG_H if lost else D_PLAIN_H
    by = h - D_PAD - D_BUTTON_H
    inner = box(D_PAD, D_PAD, w, D_TITLE_H, stacked([(title, VALUE, "#fff")], pad=0))
    if lost:
        inner += box(D_PAD, 2 * D_PAD + D_TITLE_H, w, D_DETAIL_H,
                     f'<div style="font-size:{BODY}px;line-height:42px;color:{CAPTION}">{lost}</div>')
    inner += (card(D_PAD, by, D_BUTTON_W, D_BUTTON_H, centred("Cancel", BODY)) +
              card(2 * D_PAD + D_BUTTON_W, by, D_BUTTON_W, D_BUTTON_H, centred(confirm, BODY, kit.ON), kit.DANGER))
    return box(DIALOG_X, (720 - h) // 2, DIALOG_W, h, inner, kit.glass())


def dialog_screen():
    behind = (f'<div style="position:absolute;inset:0;filter:blur(6px)">{frame_parts()}</div>'
              f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.18)"></div>')
    x, y, w = DIALOG_X + D_PAD, DIALOG_Y + D_PAD, DIALOG_W - 2 * D_PAD
    by = DIALOG_Y + DIALOG_H - D_PAD - D_BUTTON_H
    dialog = (box(DIALOG_X, DIALOG_Y, DIALOG_W, DIALOG_H, "",
                  kit.glass()) +
              slot(x, y, w, D_TITLE_H, f"Title<br>{w} × {D_TITLE_H}") +
              slot(x, y + D_TITLE_H + D_PAD, w, D_DETAIL_H, f"What is lost<br>{w} × {D_DETAIL_H}") +
              slot(x, by, D_BUTTON_W, D_BUTTON_H, f"Cancel<br>{D_BUTTON_W} × {D_BUTTON_H}") +
              slot(x + D_BUTTON_W + D_PAD, by, D_BUTTON_W, D_BUTTON_H,
                   f'<span style="color:{kit.DANGER}">Confirm, red<br>{D_BUTTON_W} × {D_BUTTON_H}</span>',
                   f"border-color:{kit.DANGER}"))
    return screen(behind + dialog)


# ---- 35.18, typing: the way a field is opened is the way it is typed: in place by the keys, a numpad by touch -----------------------

FIELD_X, FIELD_Y, FIELD_W, FIELD_H = CONTENT_X + 16, BODY_Y + 16, 432, 96     # a field: any width, 96 high

PAD_KEY, PAD_GAP = 112, 16               # the numpad's keys: the ADR's 112 px keys for a number
PAD_W = 2 * 16 + 4 * PAD_KEY + 3 * PAD_GAP                 # 528
PAD_HEAD = 96                            # what is typed and its value so far
PAD_H = 16 + PAD_HEAD + 16 + 4 * PAD_KEY + 3 * PAD_GAP + 16  # 640
PAD_X, PAD_Y = 1280 - 16 - PAD_W, (720 - PAD_H) // 2

KB_KEY_W, KB_KEY_H, KB_GAP = 108, 96, 12  # the keyboard's keys: ten across, the station's 96 px rows
KB_W = 2 * 16 + 10 * KB_KEY_W + 9 * KB_GAP                 # 1220
KB_HEAD = 80
KB_H = 16 + KB_HEAD + 16 + 5 * KB_KEY_H + 4 * KB_GAP + 16  # 656: digits, three rows of letters, Space
KB_X, KB_Y = (1280 - KB_W) // 2, 720 - 16 - KB_H
assert PAD_H <= 720 - 32 and KB_Y >= 16 and PAD_X > FIELD_X + FIELD_W

TYPING_PLACES = [("Field", f"{FIELD_W} × {FIELD_H}", "Any width, 96 high; its value at 36 px. Reached by the keys, "
                                                     "it is typed where it stands: the pale fill and a cursor; Enter "
                                                     "keeps the value, Esc puts it back."),
                 ("Actions, while typing", f"{ACT_W} × {ACT_H}", "What the content offers then: Keep and "
                                                                   "Put back.")]
PAD_PLACES = [("Numpad", f"{PAD_W} × {PAD_H}", "Opens when a number's field is touched, keyboard or not, and while "
                                                "the keyboard does not answer; over the content, beside the field, "
                                                "which stays in view. A key pressed closes it: the typing goes on in "
                                                "place."),
              ("What is typed", f"{PAD_W - 32} × {PAD_HEAD}", "The field's name and its value so far, at 36 px."),
              ("Keys", f"{PAD_KEY} × {PAD_KEY}", "The digits, minus, the point and Delete."),
              ("Cancel", f"{PAD_KEY} × {PAD_KEY}", "Leaves the value as it was."),
              ("OK", f"{PAD_KEY} × {2 * PAD_KEY + PAD_GAP}", "Keeps the value.")]
KB_PLACES = [("Keyboard", f"{KB_W} × {KB_H}", "Opens as the numpad does, for words. Over the page, most of the "
                                               "screen; it covers the field, so its top says which."),
             ("What is typed", f"{KB_W - 32} × {KB_HEAD}", "The field's name and its words so far, at 32 px."),
             ("Keys", f"{KB_KEY_W} × {KB_KEY_H}", "The digits, the letters ten across, Aa for capitals, the point, "
                                                  "the dash and Delete. #+= turns the letters into the symbols, abc "
                                                  "back: every character a password may have."),
             ("Cancel, OK", f"{KB_KEY_W * 2 + KB_GAP} × {KB_KEY_H}", "Cancel leaves the words as they were; OK keeps them, or says "
                                                                       "what they are for (Join)."),
             ("Space", f"{KB_KEY_W * 5 + 4 * KB_GAP} × {KB_KEY_H}", "A space.")]


def page_with_field(actions=("Keep", "Put back")):
    """A page whose content has one field, being typed into."""
    field = slot(FIELD_X, FIELD_Y, FIELD_W, FIELD_H, f"Field, being typed<br>{FIELD_W} × {FIELD_H}",
                 f"background:{CURRENT}")
    return frame_parts(content_words=False, actions=actions) + field


def in_place_screen():
    return screen(page_with_field(actions=("Keep", "Put back")))


def input_states():
    """The one input box in each of its states, at its size."""
    w = (1280 - 3 * 32) // 4
    cells = [("Closed: a button; nothing typed goes there", kit.input_box(0, 0, w, "Pressure", "1013.0 hPa")),
             ("Open on the value it held, marked: the first key replaces it",
              kit.card(0, 0, w, 96, stacked([("Pressure", CAP, ORANGE), (f"{kit.kept('1013.0')} hPa", VALUE, "#fff")]),
                       "#fffffe", style=kit.OPEN_LOOK)),
             ("Open and typed into: the cursor blinks", kit.card(0, 0, w, 96, stacked(
                 [("Pressure", CAP, ORANGE), (f"98{kit.CURSOR} hPa", VALUE, "#fff")]), "#fffffe", style=kit.OPEN_LOOK)),
             ("Open and empty, with what it is for", kit.find_box(0, 0, w, "", ""))]
    out = "".join(f'<div style="width:{w}px"><div class="scr" style="position:relative;width:{w}px;height:96px;'
                  f'background:none;box-shadow:none;border:0;color:#fff">{c}</div><div style="font:500 15px/20px Inter,'
                  f'sans-serif;color:#55555a;margin-top:12px">{t}</div></div>' for t, c in cells)
    return kit.themed(f'<div style="display:flex;gap:32px;width:1280px">{out}</div>')


def overlay(x, y, w, h):
    return box(x, y, w, h, "", kit.glass())


def numpad_screen():
    out = [overlay(PAD_X, PAD_Y, PAD_W, PAD_H),
           slot(PAD_X + 16, PAD_Y + 16, PAD_W - 32, PAD_HEAD, f"What is typed<br>{PAD_W - 32} × {PAD_HEAD}")]
    keys = [["1", "2", "3", "Delete"], ["4", "5", "6", "Cancel"], ["7", "8", "9", "OK"], ["−", "0", ".", None]]
    ky = PAD_Y + 16 + PAD_HEAD + 16
    for r, line in enumerate(keys):
        for c, k in enumerate(line):
            if k is None:
                continue
            h = 2 * PAD_KEY + PAD_GAP if k == "OK" else PAD_KEY
            out.append(slot(PAD_X + 16 + c * (PAD_KEY + PAD_GAP), ky + r * (PAD_KEY + PAD_GAP), PAD_KEY, h, k))
    return screen(page_with_field() + "".join(out))


def keyboard_screen():
    out = [overlay(KB_X, KB_Y, KB_W, KB_H),
           slot(KB_X + 16, KB_Y + 16, KB_W - 32, KB_HEAD, f"What is typed  ·  {KB_W - 32} × {KB_HEAD}")]
    rows = [list("1234567890"), list("qwertyuiop"), list("asdfghjkl") + ["Del"], ["Aa"] + list("zxcvbnm") + [".", "−"],
            [("Cancel", 2), ("#+=", 1), ("Space", 5), ("OK", 2)]]
    ky = KB_Y + 16 + KB_HEAD + 16
    for r, line in enumerate(rows):
        x = KB_X + 16
        for k in line:
            k, span = k if isinstance(k, tuple) else (k, 1)
            w = span * KB_KEY_W + (span - 1) * KB_GAP
            out.append(slot(x, ky + r * (KB_KEY_H + KB_GAP), w, KB_KEY_H, k))
            x += w + KB_GAP
    return screen(page_with_field() + "".join(out))


# ---- 35.18, a drop-down list, a choice of a set and a stepper --------------------------------------------------------

DD_ROW_H, DD_ROWS = 96, 4                # the list's rows: buttons, 16 apart; four fit under a field at the top
DD_W = FIELD_W
DD_H = 16 + DD_ROWS * DD_ROW_H + (DD_ROWS - 1) * 16 + 16    # 464 with four rows

CHOICE_W, CHOICES = 208, 4               # a choice of a set: up to four, shown whole
STEP_KEY, STEP_VALUE = 96, 240           # a stepper: minus, the value, plus
CHOICE_Y = FIELD_Y
STEP_Y = CHOICE_Y + 96 + 48

DD_PLACES = [("Drop-down, closed", f"{FIELD_W} × {FIELD_H}", "A field showing the value picked. Enter or a tap "
                                                              "opens it."),
             ("The list", f"{DD_W} × {DD_H} at most", "Over the page, under its field or above it, on the side "
                                                         "with more room; its edges the field's. As many rows show as "
                                                         "fit there, four at most; the rest scroll."),
             ("Item", f"{DD_W - 32} × {DD_ROW_H}", "One value at 32 px; the picked one ticked. ↑ ↓ move, Enter or a "
                                                   "tap picks, Esc closes it as it was.")]
OTHER_PLACES = [("Choice", f"{CHOICE_W} × 96", f"One of a set of up to {CHOICES}, shown whole: white with an edge, the "
                                                "picked one ticked. ← → or a tap picks. On and off is a set of two."),
                ("Minus, plus", f"{STEP_KEY} × {STEP_KEY}", "Step the value down or up; the − and + keys too."),
                ("Stepper's value", f"{STEP_VALUE} × 96", "A field: stepped, or typed in place as any field.")]


def list_place(fx, fy):
    """Where a field's list opens: on the side of the field with more room, as many rows as fit there."""
    under, above = 704 - (fy + FIELD_H + 8), fy - 8 - 16
    room = max(under, above) if under < DD_H else under
    n = min(DD_ROWS, (room - 16) // (DD_ROW_H + 16))
    h = 16 + n * DD_ROW_H + (n - 1) * 16 + 16
    return fx, (fy + FIELD_H + 8 if room == under else fy - 8 - h), n, h


def dropdown_screen(fx=FIELD_X, fy=FIELD_Y):
    lx, ly, n, h = list_place(fx, fy)
    assert 16 <= ly and ly + h <= 704 and lx + DD_W <= CONTENT_X + CONTENT_W and n >= 2
    closed = slot(fx, fy, FIELD_W, FIELD_H, f"Drop-down, open<br>{FIELD_W} × {FIELD_H}", f"background:{CURRENT}")
    items = "".join(slot(lx + 16, ly + 16 + i * (DD_ROW_H + 16), DD_W - 32, DD_ROW_H,
                         ("✓ " if i == 1 else "") + f"Item {i + 1}" + ("  ·  picked" if i == 1 else "") +
                         f"<br>{DD_W - 32} × {DD_ROW_H}")
                    for i in range(n))
    return screen(frame_parts(content_words=False) + closed + overlay(lx, ly, DD_W, h) + items)


DD_CORNER_X, DD_CORNER_Y = CONTENT_X + CONTENT_W - 16 - FIELD_W, CONTENT_Y + CONTENT_H - 16 - FIELD_H


def inputs_screen():
    choices = "".join(slot(FIELD_X + i * (CHOICE_W + 16), CHOICE_Y, CHOICE_W, 96,
                           ("✓ " if i == 0 else "") + f"Choice {i + 1}<br>{CHOICE_W} × 96",
                           f"background:{kit.raised()}")
                      for i in range(CHOICES))
    sx = FIELD_X
    stepper = (slot(sx, STEP_Y, STEP_KEY, STEP_KEY, "−") +
               slot(sx + STEP_KEY + 16, STEP_Y, STEP_VALUE, 96, f"Value<br>{STEP_VALUE} × 96", f"background:{kit.raised()}") +
               slot(sx + STEP_KEY + 16 + STEP_VALUE + 16, STEP_Y, STEP_KEY, STEP_KEY, "+"))
    return screen(frame_parts(content_words=False) + choices + stepper)


# ---- 35.18, what scrolls: a list beside its open row's detail, a table under its header -------------------------------

SCROLL_W = 8                             # where a scroll stands: shown only when the rows don't fit
LIST_W, LIST_ROW_H = 480, 96             # a list: rows the station's button height, 16 apart
LIST_ROW_W = LIST_W - 16 - SCROLL_W
DETAIL_X, DETAIL_W = CONTENT_X + LIST_W + 16, CONTENT_W - LIST_W - 16
VALUE_W, VALUE_H, LABEL_H = (DETAIL_W - 16) // 2, 96, 72
LIST_FIT = (BODY_ACT_H + 16) // (LIST_ROW_H + 16)        # a list's rows above a page's actions: 4
TABLE_HEAD_H, TABLE_ROW_H = 40, 48       # a table: a header that stays, rows of 48 that scroll under it
TABLE_ROWS = (BODY_H - TABLE_HEAD_H - 8) // TABLE_ROW_H
TABLE_ROW_W = CONTENT_W - 16 - SCROLL_W
assert TABLE_HEAD_H + 8 + TABLE_ROWS * TABLE_ROW_H == BODY_H

LIST_PLACES = [("List", f"{LIST_W} × {BODY_ACT_H}", "Rows that scroll in their own place, by ↑ ↓ or a finger; the title "
                                                "row and the actions stay where they are."),
               ("Row", f"{LIST_ROW_W} × {LIST_ROW_H}", "One thing: its name at 32 px, a second line at 24 px. A tap "
                                                       "opens it (the pale fill); the actions under the content then "
                                                       "hold what can be done to it. No buttons on a row."),
               ("Scroll", f"{SCROLL_W} × {BODY_ACT_H}", "Where the rows stand; shown only when they don't all fit."),
               ("Detail", f"{DETAIL_W} × {BODY_ACT_H}", "The open row's labels and values, above the actions; "
                                                        f"{BODY_H} high on a page with none."),
               ("Label", f"{DETAIL_W} × {LABEL_H}", "One line at 32 px, or two at 24 px, and no more: what doesn't fit "
                                                    "is not a label, and not for the station."),
               ("Value", f"{VALUE_W} × {VALUE_H}", "Its name at 24 px, the value at 36 px."),
               ("Grid", "cards of one size", "Cards in rows of up to five, the scroll's place kept beside them; past "
                                             "what fits, the rows scroll as a list's.")]
TABLE_PLACES = [("Header", f"{TABLE_ROW_W} × {TABLE_HEAD_H}", "The columns' names at 24 px; it stays while the rows "
                                                              "scroll."),
                ("Row", f"{TABLE_ROW_W} × {TABLE_ROW_H}", "One line of values at 32 or 36 px, each a label's length "
                                                          "at most. Read, not tapped: rows to tap make a list. Values that can't be given "
                                                          "are one tag across their columns: Beyond TAC22-16."),
                ("Scroll", f"{SCROLL_W} × {BODY_H - TABLE_HEAD_H - 8}", "As a list's.")]


def scroll_bar(x, y, h, at=0.0, part=0.35):
    """A scroll's place, and the part of the rows in view."""
    return (box(x, y, SCROLL_W, h, "", "background:#424242;border-radius:4px") +
            box(x, y + int(h * at), SCROLL_W, int(h * part), "", "background:#757575;border-radius:4px"))


def list_screen():
    rows = "".join(slot(CONTENT_X, BODY_Y + i * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H,
                        ("✓ " if i == 0 else "") + f"Row {i + 1}" + ("  ·  picked" if i == 0 else "") +
                        ("  ·  open" if i == 1 else "") + f"<br>{LIST_ROW_W} × {LIST_ROW_H}",
                        f"background:{CURRENT}" if i == 1 else "")
                   for i in range(LIST_FIT))
    bar = scroll_bar(CONTENT_X + LIST_W - SCROLL_W, BODY_Y, BODY_ACT_H, at=0.0, part=0.36)
    detail = slot(DETAIL_X, BODY_Y, DETAIL_W, LABEL_H, f"Label  ·  {DETAIL_W} × {LABEL_H}")
    vy = BODY_Y + LABEL_H + 16
    detail += "".join(slot(DETAIL_X + c * (VALUE_W + 16), vy + r * (VALUE_H + 16), VALUE_W, VALUE_H,
                           f"Value<br>{VALUE_W} × {VALUE_H}") for r in range(3) for c in range(2))
    body = rows + bar + detail
    return screen(frame_parts(actions=("Action 1", "Action 2", "Action 3", "Action 4"), body=body))


def table_screen():
    head = slot(CONTENT_X, BODY_Y, TABLE_ROW_W, TABLE_HEAD_H, f"Header  ·  {TABLE_ROW_W} × {TABLE_HEAD_H}",
                "border-radius:12px")
    ry = BODY_Y + TABLE_HEAD_H + 8
    rows = "".join(slot(CONTENT_X, ry + i * TABLE_ROW_H, TABLE_ROW_W, TABLE_ROW_H,
                        f"Row {i + 4}  ·  {TABLE_ROW_W} × {TABLE_ROW_H}",
                        "border-radius:0;border-width:1px 2px;" if 0 < i < TABLE_ROWS - 1 else
                        ("border-radius:12px 12px 0 0;border-bottom-width:1px;" if i == 0 else
                         "border-radius:0 0 12px 12px;border-top-width:1px;"))
                   for i in range(TABLE_ROWS))
    bar = scroll_bar(CONTENT_X + CONTENT_W - SCROLL_W, ry, TABLE_ROWS * TABLE_ROW_H, at=0.2, part=0.55)
    return screen(frame_parts(body=head + rows + bar))


# ---- 35.0, the first page: the places, in 35.18's frame ---------------------------------------------------------------

def place_icon(kind, c=ORANGE):
    if kind == "targets":
        return (f'<circle cx="12" cy="12" r="9.5" fill="none" stroke="{c}" stroke-width="2.4"></circle>'
                f'<circle cx="12" cy="12" r="5" fill="none" stroke="{c}" stroke-width="2.4"></circle>'
                f'<circle cx="12" cy="12" r="1.6" fill="{c}"></circle>')
    if kind == "dope":                       # a card of rows
        return (f'<rect x="3" y="2.5" width="18" height="19" rx="2.5" fill="none" stroke="{c}" stroke-width="2.4">'
                f'</rect><path d="M7 8 L17 8 M7 12 L17 12 M7 16 L13 16" stroke="{c}" stroke-width="2.4" '
                f'stroke-linecap="round"></path>')
    return kit.rail_icon("match" if kind == "resolver" else kind, c)


HOME_PLACES = [("targets", "Targets"), ("resolver", "Resolver"), ("dope", "Dope card"), ("weather", "Weather"),
          ("rifles", "Rifles"), ("settings", "Settings")]


def first_page(update=False, off=False, status=None):
    w, h = (CONTENT_W - 48) // 4, (BODY_H - 16) // 2
    tag_ = lambda name: tag("Update", CAP) if update and name == "Settings" else ""
    tiles = "".join(card(CONTENT_X + (i % 4) * (w + 16), BODY_Y + (i // 4) * (h + 16), w, h,
                         f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;'
                         f'justify-content:center;gap:20px">{kit._svg(72, place_icon(kind))}'
                         f'<div style="font-size:{BODY}px;line-height:38px">{name}</div>{tag_(name)}</div>')
                    for i, (kind, name) in enumerate(HOME_PLACES))
    return screen((status or (status_lines(off=("Rifle", "Kestrel")) if off else status_lines())) + tiles)   # no Back, no title


B0F_TITLE = "35.0 The first page"
def B0F():
    return (title(B0F_TITLE, "The root of the tree, in 35.18's frame: the places, and no Back. The station starts here. "
                             "Targets has the matches and the lists made by hand (35.30).") +
            row(col(1280, frame_label("AS THE STATION STARTS"), first_page()), top=28) +
            row(col(1280, frame_label("A NEW FIRMWARE FOUND"), first_page(update=True)), top=48))


# ---- 35.1 redrawn in 35.18's frame ---------------------------------------------------------------------------------------

def status_lines(links=("Rifle", "Kestrel"), live=("Kestrel",), battery=82, off=()):
    """The status: each link by its icon, then the battery, one to a status line."""
    lines = [kit.link_line(n, "off" if n in off else "live" if n in live else "quiet") for n in links]
    lines.append(f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit.battery_icon(battery)}'
                 f'<div style="margin-left:8px;font-size:{CAP}px;line-height:28px">'
                 f'{battery}%</div></div>')
    return status_row(lines)


def status_row(lines):
    """Status lines, the links first and the battery last, set at the top row's right end: two to a column, the
    battery first. The whole corner is a button (35.28)."""
    lines = lines[::-1]
    cols = -(-len(lines) // 2)
    x0 = CONTENT_X + CONTENT_W - cols * STATUS_COL
    return card(x0 + 4, CONTENT_Y, cols * STATUS_COL - 4, TITLE_H, "") + "".join(
        box(CONTENT_X + CONTENT_W - (i // 2 + 1) * STATUS_COL + 16, CONTENT_Y + 8 + (i % 2) * STATUS_LINE,
            STATUS_COL - 16, 36, ln) for i, ln in enumerate(lines))


def actions(acts, ring=None):
    """A page's actions, (words, second line), in a row at the content's foot from its right end, in the order the
    page is worked; ring: the one ringed, the keys' place (35.8)."""
    out = ""
    for i, (w, sub) in enumerate(acts):
        x = act_x(i, len(acts))
        out += card(x, ACT_Y, ACT_W, ACT_H, centred(w, BODY, sub=sub, sub_colour=CAPTION))
        if ring == w:
            out += box(x, ACT_Y, ACT_W, ACT_H, "", RING)
    return out


def rail_actions(acts):
    """(words, second line, next): the page's next step last in the row, where its order ends."""
    acts = [a for a in acts if not a[2]] + [a for a in acts if a[2]]
    return actions([(w, sub) for w, sub, _ in acts])


def title_of(words):
    end = TITLE_X + 8 + min(round(kit.plex_len(words, BODY)), TITLE_W - 16) + 16
    return f"<!--title:{end}-->" + back(CONTENT_X, CONTENT_Y) + kit.page_title(TITLE_X + 8, CONTENT_Y, words, w=TITLE_W - 16)


FORTY_NAMES = ["Log", "Barricade", "Tank trap", "Ramp", "Rooftop", "Tyre", "Spool", "Rungs", "Prone", "Skills"]
FORTY_RANGES = [st[2] if all(st[2]) else [89, 114, 143] for st in kit.STAGES]      # every stage's targets ranged
FORTY = [(n, FORTY_NAMES[(n - 1) % 10], FORTY_RANGES[(n - 1) % 10] if n % 7 != 3 else [None, None, None],
          "sent" if n < 21 else "on" if n == 21 else "find" if n % 7 == 3 else "drops", f"{8 + n // 4:02d}:{n % 4 * 15:02d}")
         for n in range(1, 41)]


def match_framed(stages=kit.STAGES, name="Rimfire PRS, round two", first=0, nxt=("Next: stage 4", "Port holes"),
                 status=None):
    """The match's stage cards, rows of five, the scroll's place kept; first is the first card in view."""
    far, step = kit.scale_end(max(r for st in stages for r in st[2] if r))
    cw, ch = (CONTENT_W - 16 - SCROLL_W - 4 * 16) // 5, (BODY_ACT_H - 16) // 2
    shown = stages[first:first + 10]
    grid = "".join(kit.stage_card(CONTENT_X + (i % 5) * (cw + 16), BODY_Y + (i // 5) * (ch + 16), cw, ch, st, far, step)
                   for i, st in enumerate(shown))
    rows = -(-len(stages) // 5)
    bar = (scroll_bar(CONTENT_X + CONTENT_W - SCROLL_W, BODY_Y, BODY_ACT_H, at=first // 5 / rows, part=2 / rows)
           if rows > 2 else "")
    on = next((f"stage {st[0]}" for st in stages if st[3] in ("on", "again")), nxt[0].removeprefix("Next: "))
    acts = [(nxt[0], nxt[1], True), ("Squad", on, False)]                    # on the stage being shot
    return screen(rail_actions(acts) + (status or status_lines()) + title_of(name) + grid + bar)


B1_TITLE = "35.1 The match"
def B1():
    return (title(B1_TITLE, "In 35.18's frame: a card a stage, how far its targets are and where it stands; the "
                               "next stage to shoot is the last action, where Enter starts.") +
            row(match_framed(), top=28) +
            row(col(1280, frame_label("FORTY STAGES: THE ROWS SCROLL, HERE AT STAGES 21 TO 30"),
                    match_framed(FORTY, "Extremes: a two-day match of forty stages", 20,
                                 ("Next: stage 22", "Barricade"))), top=48))


# ---- 35.2 redrawn in 35.18's frame ---------------------------------------------------------------------------------------

def send_card(x, y, state="send", time="08:42", moved="0.2", w=ACT_W):
    """The stage's step to the rifle, the last of its actions, in each of its states: a plain card (35.21: no main
    action), its words the state."""
    words = {"weather": ("Weather", "then Send"), "wind": ("Wind", "then Send"), "send": ("Send", "to the rifle"),
             "waiting": ("Waiting" + kit.WORKING, "Rifle: swipe up, then Pull"),
             "on": (f"{kit.CHECK_INLINE} On the rifle", f"since {time}"), "again": ("Send again", f"holds moved {moved}"),
             "ranges": ("Ranges", "then Send"), "change": ("Change", "to put it right"),
             "rows": ("How to shoot", "14 rows of 12")}.get(state, ("Try again", "rifle not linked"))
    return card(x, y, w, ACT_H, centred(words[0], 28 if state == "on" else BODY, "#fff", words[1], CAPTION, CAP))


DOPE_COLS = [("Target", 300), ("Range", 220), ("Size, mil", 200), ("Elevation, mil", 220), ("Wind, mil", 284)]
assert sum(w for _, w in DOPE_COLS) == TABLE_ROW_W


def dope_table(targets, pulled=(), cols=DOPE_COLS, rows=TABLE_ROWS):
    """beyond: targets past the rifle's reach (no holds), a tag across their holds; a range of None: Range?"""
    """The stage's dope in 35.18's table: a header that stays, a row of 48 for each target, read, not tapped."""
    beyond = {t[0] for t in targets if t[1] and kit.holds_text(t[1]) is None}
    letters, _ = kit.rifle_rows([t for t in targets if t[0] not in pulled and t[0] not in beyond and t[1]])
    letters = iter(letters)
    cell = lambda w, inner: (f'<div style="flex:none;width:{w}px;padding-left:16px;box-sizing:border-box;'
                             f'white-space:nowrap">{inner}</div>')
    c0, c1, c2, c3, c4 = (w for _, w in cols)
    row_w = sum(w for _, w in cols)
    head_ = "".join(cell(w, n) for n, w in cols)
    out = [box(CONTENT_X, BODY_Y, row_w, TABLE_HEAD_H,
               f'<div style="height:100%;display:flex;align-items:center;font-size:{CAP}px;color:{CAPTION}">{head_}</div>')]
    if len(targets) > rows:
        out.append(scroll_bar(CONTENT_X + row_w + 16, BODY_Y + TABLE_HEAD_H + 8, rows * TABLE_ROW_H,
                              0.0, rows / len(targets)))
    for i, (tid, r, size_mm) in enumerate(targets[:rows]):
        if tid in beyond or not r:
            cells = (cell(c0, f'<span style="font-size:{VALUE}px">{tid}</span>') +
                     (cell(c1, f'<span style="font-size:{BODY}px">{r} m</span>') + cell(c2, "") +
                      cell(c3 + c4, tag(f"Beyond {kit.RIFLE}", CAP)) if r else cell(c1, tag("Range?", CAP))))
            out.append(box(CONTENT_X, BODY_Y + TABLE_HEAD_H + 8 + i * TABLE_ROW_H, row_w, TABLE_ROW_H,
                           f'<div style="height:100%;display:flex;align-items:center;line-height:44px">{cells}</div>',
                           "border-bottom:2px solid #424242;box-sizing:border-box"))
            continue
        if tid in pulled:
            cells = (cell(c0, f'<span style="font-size:{VALUE}px;color:{CAPTION}"><s>{tid}</s></span>') +
                     cell(c1, f'<span style="font-size:{BODY}px;color:{CAPTION}"><s>{r} m</s></span>') +
                     cell(c2 + c3 + c4, tag("Pulled at the match", CAP)))
            out.append(box(CONTENT_X, BODY_Y + TABLE_HEAD_H + 8 + i * TABLE_ROW_H, row_w, TABLE_ROW_H,
                           f'<div style="height:100%;display:flex;align-items:center;line-height:44px">{cells}</div>',
                           "border-bottom:2px solid #424242;box-sizing:border-box"))
            continue
        e, w_, g = kit.holds_text(r)
        # the target's row on the rifle and its name, one fact: "A: T1" (targets with the same holds share a letter)
        vals = [(f"{next(letters)}: {tid}", VALUE, "#fff"), (f"{r} m", BODY, "#fff"),
                (f"{kit.mil(size_mm, r):.2f}", BODY, CAPTION), (e, VALUE, "#fff"),
                (f'{w_}<span style="font-size:{CAP}px;color:{CAPTION}"> /{g}</span>', VALUE, "#fff")]
        cells = "".join(cell(w, f'<span style="font-size:{sz}px;color:{c}">{v}</span>')
                        for (_, w), (v, sz, c) in zip(cols, vals))
        out.append(box(CONTENT_X, BODY_Y + TABLE_HEAD_H + 8 + i * TABLE_ROW_H, row_w, TABLE_ROW_H,
                       f'<div style="height:100%;display:flex;align-items:center;line-height:44px">{cells}</div>',
                       "border-bottom:2px solid #424242;box-sizing:border-box"))
    return "".join(out)


RING = f"outline:4px solid {ORANGE};outline-offset:4px;border-radius:22px"


def stage_framed(state="send", targets=kit.PORT, name="Stage 4 • Port holes", ring=False, rifle="quiet", battery=82,
                 extra="", table=True, pulled=()):
    """The stage's page: the dope across the width; its actions at the foot in the order a stage is worked (put
    right, ranged, planned, sent), the step to the rifle last. Once the stage is on the rifle, the plan is made: the
    shooter's calls take How to shoot's place."""
    sent = state in ("on", "again")
    run = ("The calls", "where it hit") if sent else ("How to shoot", "no plan yet")
    others = [("Change", "the stage"), ("Ranges", "and aim")] + ([run] if state != "ranges" else [])
    others = [o for o in others if not (state == "change" and o[0] == "Change")]
    n = len(others) + 1
    sx = act_x(n - 1, n)
    focus = box(sx, ACT_Y, ACT_W, ACT_H, "", RING) if ring else ""
    rows = (BODY_ACT_H - TABLE_HEAD_H - 8) // TABLE_ROW_H
    return screen("".join(card(act_x(i, n), ACT_Y, ACT_W, ACT_H, centred(w, BODY, sub=sub, sub_colour=CAPTION))
                          for i, (w, sub) in enumerate(others)) +
                  send_card(sx, ACT_Y, state) + focus +
                  status_lines3(rifle=rifle, battery=battery) +
                  title_of(fit(name, BODY, TITLE_W - 24)) + (dope_table(targets, pulled, rows=rows) if table else "") + extra)


def send_states():
    """Send in each of its states, at an action's size."""
    cells = [("ranges", "A range missing"), ("weather", "No temperature, or no pressure"),
             ("wind", "No wind at all yet"), ("send", "Whole, not on the rifle"),
             ("waiting", "Sent: taken on Pull"), ("on", "On the rifle"), ("again", "On the rifle, wind moved"),
             ("change", "Can't be planned"), ("rows", "More rows than the rifle's card"),
             ("nolink", "The rifle's link down")]
    out = ""
    for i, (st, cap) in enumerate(cells):
        x, y = (i % 4) * (ACT_W + 20), (i // 4) * 148
        out += (f'<div style="position:absolute;left:{x}px;top:{y}px;width:{ACT_W}px;font:600 14px Inter,sans-serif;'
                f'color:#55555a">{cap}</div>')
        out += (f'<div style="position:absolute;left:{x}px;top:{y + 24}px">' +
                kit.themed(f'<div style="position:relative;width:{ACT_W + 16}px;height:112px;background:#000;'
                           f'border-radius:6px">{send_card(8, 8, st)}</div>') + '</div>')
    return f'<div style="position:relative;width:1280px;height:432px">{out}</div>'


B2_TITLE = "35.2 A stage"
def B2():
    return (title(B2_TITLE, "In 35.18's frame: the stage's dope across the width; its actions at the foot in the "
                               "order a stage is worked, Send last; How to shoot until it is on the rifle, then the calls, and "
                               "the squad's times once it is shot.") +
            row(stage_framed(), top=28) +
            row(col(1280, frame_label("ON THE RIFLE: WHERE THE SHOTS WENT TAKES HOW TO SHOOT'S PLACE"), stage_framed("on")),
                top=48) +
            row(col(1280, frame_label("WITH THE SHOOTER'S NOTES (35.10)"), stage_framed(
                extra=box(CONTENT_X, ACT_Y - 16 - 88, CONTENT_W, 88, notes_words(STAGE_NOTES, w=CONTENT_W - 40),
                          f"background:{kit.raised()};border-radius:22px"))), top=48) +
            row(col(1280, frame_label("SEND, IN EACH OF ITS STATES"), send_states()), top=40))


# ---- 35.3 redrawn in 35.18's frame ---------------------------------------------------------------------------------------

DX, DW = CONTENT_X + LIST_W + 16, CONTENT_W - LIST_W - 16      # the detail beside the list
HALF = (DW - 16) // 2
KEYS_ICON = ('<rect x="1.5" y="5" width="21" height="14" rx="2.5" fill="none" stroke="{c}" stroke-width="2.2"></rect>'
             '<path d="M5 9 L7 9 M10 9 L12 9 M15 9 L17 9 M7 15 L17 15" stroke="{c}" stroke-width="2.2" '
             'stroke-linecap="round"></path>')


def status_lines3(rifle="quiet", keys=None, extra=(), battery=82):
    """The status: the rifle, the Kestrel and the battery, and the keyboard when it stops answering."""
    lines = []
    if keys:
        c = CAPTION
        icon = KEYS_ICON.format(c=c) + f'<path d="M3 3 L21 21" stroke="{c}" stroke-width="2.6" stroke-linecap="round"></path>'
        lines.append(f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit._svg(26, icon)}'
                     f'<div style="width:14px"></div><div style="margin-left:4px;font-size:{CAP}px;line-height:28px;'
                     f'color:{CAPTION}">Keyboard</div></div>')
    for n, st in extra:
        if n == "Wi-Fi":                     # its own icon: the network's arcs, orange when it is on
            lines.append(f'<div style="display:flex;align-items:center;gap:4px;height:36px">'
                         f'{kit._svg(26, kit.wifi_arcs(ORANGE))}'
                         f'<div style="width:14px"></div><div style="margin-left:4px;font-size:{CAP}px;'
                         f'line-height:28px">{n}</div></div>')
        elif n == "GNSS":                    # its state and its words (35.35)
            lines.append(gnss_line(*st))
        else:
            lines.append(kit.link_line(n, st))
    lines += [kit.link_line("Rifle", rifle), kit.link_line("Kestrel", "live"),
              f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit.battery_icon(battery)}'
              f'<div style="margin-left:8px;font-size:{CAP}px;line-height:28px">'
              f'{tag(f"{battery}%", CAP, pad=8) if battery <= 15 else f"{battery}%"}</div></div>']
    return status_row(lines)


def target_line(i, t, open_=False, typing=None, first=0):
    """A target in the list: its name, its range and direction, how the direction was found and the wind's clock."""
    tid, r, brg, how, _ = t
    rng = kit.typed_within(typing, " m") if typing is not None else f"{r} m" if r else tag("Range?", CAP)
    where = f" • {brg}°" if brg is not None else ""
    clock_ = kit.unit_clock(kit.WIND[2] - (brg if brg is not None else kit.REF))
    second = f"{how or 'not aimed'} • Wind {clock_}" if r else (how or "not aimed")
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;gap:16px;box-sizing:border-box">'
             f'<div style="font-size:{VALUE}px;line-height:40px;width:56px">{tid}</div>'
             f'<div style="flex:1;min-width:0">{stacked([(rng + where, BODY, "#fff"), (second, CAP, CAPTION)], pad=0)}'
             f'</div></div>')
    return card(CONTENT_X, BODY_Y + (i - first) * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H, inner,
                CURRENT if open_ else kit.GREY)


def targets_list(open_=1, typing="135"):
    """The targets, then the wind: four rows show above the actions, the rest scroll, the open one in view."""
    n = len(kit.KYL) + 1
    first = max(0, open_ - LIST_FIT + 1)
    rows = "".join(target_line(i, t, i == open_, typing if i == open_ else None, first)
                   for i, t in enumerate(kit.KYL) if first <= i < first + LIST_FIT)
    wind = stacked([(f"Wind {kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s", BODY, "#fff"), (f"from {kit.WIND[2]}°", CAP, CAPTION)])
    if n - 1 < first + LIST_FIT:
        rows += card(CONTENT_X, BODY_Y + (n - 1 - first) * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H, wind,
                     CURRENT if open_ == 4 else kit.GREY)
    return rows + scroll_bar(CONTENT_X + LIST_W - SCROLL_W, BODY_Y, BODY_ACT_H, first / n, LIST_FIT / n)


def value_box(x, y, w, name, value, h=96):
    return box(x, y, w, h, stacked([(name, CAP, CAPTION), (value, VALUE, "#fff")]), kit.INFO_RING)


def holds_button(x, w, name, holds):
    """A target's holds: a button that asks the resolver what if (35.29)."""
    return card(x, BODY_Y, w, 96, f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;'
                                  f'padding:0 20px;box-sizing:border-box"><div>'
                                  f'{stacked([(name, CAP, CAPTION), (holds, VALUE, "#fff")], pad=0)}</div>'
                                  f'<div style="font-size:{CAP}px;color:{CAPTION}">what if</div></div>')


def target_detail(t=kit.KYL[1]):
    """The open target: its direction, its holds, and the stage from above."""
    tid, r, brg, how, _ = t
    e, wh = kit.target_holds(r, brg)
    return (kit.field_row(DX, BODY_Y, HALF, 96, "Direction", f"{brg}°", sub=how) +
            holds_button(DX + HALF + 16, HALF, "Holds, mil", f"{e}&nbsp;&nbsp;{wh}") +
            kit.panel(DX, BODY_Y + 112, DW, BODY_ACT_H - 112, kit.from_above))


def targets_framed(keys=True):
    acts = [("Next", "then T3", True), ("Aim", "T2", False), ("North", kit.NORTH_WORDS, False)]
    body = targets_list() + target_detail()
    if not keys:                             # the numpad over the detail, the open row's range beside it
        px = CONTENT_X + CONTENT_W - PAD_W
        body += overlay(px, PAD_Y, PAD_W, PAD_H) + \
            box(px + 16, PAD_Y + 16, PAD_W - 32, PAD_HEAD, stacked([("T2 • Range", CAP, ORANGE),
                                                                   (f"135{kit.CURSOR} m", VALUE, "#fff")]),
                f"{kit.OPEN_LOOK}border-radius:22px")
        keys_ = [["1", "2", "3", "Delete"], ["4", "5", "6", "Cancel"], ["7", "8", "9", "OK"], ["−", "0", ".", None]]
        ky = PAD_Y + 16 + PAD_HEAD + 16
        for r_, line in enumerate(keys_):
            for c_, k in enumerate(line):
                if k is None:
                    continue
                kx, kyy = px + 16 + c_ * (PAD_KEY + PAD_GAP), ky + r_ * (PAD_KEY + PAD_GAP)
                if k == "OK":
                    body += kit.action(kx, kyy, PAD_KEY, 2 * PAD_KEY + PAD_GAP, "OK")
                else:
                    body += card(kx, kyy, PAD_KEY, PAD_KEY, centred(k, 40 if len(k) == 1 else CAP))
    return screen(rail_actions(acts) + status_lines3(keys=not keys) + title_of("Ranges • Stage 9") + body)


def wind_framed():
    """The Wind row open: the wind's values in the detail, the clock at T1 the control under them."""
    acts = [("Read", "the Kestrel", False), ("Aim", "into the wind", False), ("North", kit.NORTH_WORDS, False)]
    # where the wind is from is said once: the ring, its bearing and its clock at T1 in the ring's corner
    detail = (kit.field_row(DX, BODY_Y, HALF, 96, "Wind", "2.0 m/s") +
              kit.field_row(DX + HALF + 16, BODY_Y, HALF, 96, "Gust", "3.5 m/s") +
              kit.panel(DX, BODY_Y + 112, DW, BODY_ACT_H - 112, kit.wind_ring) +
              box(DX + 20, BODY_Y + 128, 150, 96, stacked([("290°", VALUE, "#fff"), ("2:00 at T1", CAP, CAPTION)],
                                                          pad=0)))
    return screen(rail_actions(acts) + status_lines3() + title_of("Ranges • Stage 9") + targets_list(open_=4) + detail)


def aim_framed(north=True):
    """Aiming at a target, the station upright, its back to it: the live direction and inclination, the needle."""
    big = "256°" if north else "24° right of T1"
    vals = value_box(CONTENT_X, BODY_Y, 296, "Direction", big) + value_box(CONTENT_X, BODY_Y + 112, 296, "Inclination",
                                                                         "2° up")
    shown = kit.KYL if north else [t for t in kit.KYL if t[3] == "aimed"]
    pic = kit.panel(CONTENT_X + 312, BODY_Y, CONTENT_W - 312, BODY_ACT_H,
                    lambda w, h: kit.from_above(w, h, shown, needle=("T3", 160, 256), north=north))
    return screen(rail_actions([("Set", "T3, 160 m", True)]) + status_lines3() + title_of("Aim at T3") + vals + pic)


def aim_after_restart(name="T3"):
    """The station started again since T1 was aimed: its yaw counts from another zero, so T1 is aimed once more first."""
    back_on = name == "T1"
    words = "Aim T1 as before, tap Set" if back_on else "Directions count from T1"
    vals = (value_box(CONTENT_X, BODY_Y, 296, "Direction", "232°" if back_on else "Aim T1 first") +
            value_box(CONTENT_X, BODY_Y + 112, 296, "Inclination", "2° up") +
            box(CONTENT_X + 20, BODY_Y + 232, 260, 96, words, f"font-size:{BODY}px;line-height:42px"))
    pic = kit.panel(CONTENT_X + 312, BODY_Y, CONTENT_W - 312, BODY_ACT_H, kit.from_above)
    act = ("Set", "T1, 110 m", True) if back_on else ("Aim T1", "then T3", True)
    return screen(rail_actions([act]) + status_lines3() + title_of(f"Aim at {name}") + vals + pic)


def north_framed():
    """North, the station having no compass: from the rifle, lined up beside it, or a bearing for the way it points."""
    picks = choice(CONTENT_X, BODY_Y, 208, 96, "Rifle", picked=True) + choice(CONTENT_X + 224, BODY_Y, 208, 96, "Bearing")
    pic = kit.panel(CONTENT_X + 448, BODY_Y, CONTENT_W - 448, BODY_ACT_H, kit.from_above)
    return screen(rail_actions([("Set", "lined up", True)]) + status_lines3() + title_of("North") + picks + pic)


B3_TITLE = "35.3 The stage's ranges"
def B3():
    return (title(B3_TITLE, "In 35.18's frame: the targets a list, the open one's direction, holds and the stage "
                               "from above beside it; the wind the list's last row; aiming and north pages of their own.") +
            row(col(1280, frame_label("THE TARGETS, A RANGE TYPED IN THE OPEN ROW"), targets_framed()), top=28) +
            row(col(1280, frame_label("THE WIND ROW OPEN"), wind_framed()), top=48) +
            row(col(1280, frame_label("AIMING"), aim_framed()), top=48) +
            row(col(1280, frame_label("NORTH"), north_framed()), top=48) +
            row(col(1280, frame_label("BEFORE NORTH IS SET"), aim_framed(north=False)), top=48) +
            row(kit._half("THE STATION STARTED AGAIN SINCE: A TARGET NOT AIMED WAITS FOR T1", aim_after_restart()) +
                kit._half("T1 AGAIN: IT KEEPS ITS DIRECTION, THEN BACK TO T3", aim_after_restart("T1")), top=48) +
            row(col(1280, frame_label("A RANGE TOUCHED, OR NO KEYBOARD: THE NUMPAD OVER THE DETAIL"),
                    targets_framed(keys=False)), top=48))


# ---- 35.4 to 35.7 redrawn in 35.18's frame ------------------------------------------------------------------------------

THIRD = (CONTENT_W - 32) // 3


def weather_framed(meter=False, gnss=None, hand=False):
    """The weather's source and values, then the wind: its dial, the wind in use, its speed, the window it is taken over."""
    readings = kit.RECORD if meter else kit.KESTREL_READINGS
    hw = (CONTENT_W - 432 - 32) // 2
    top = (choice(CONTENT_X, BODY_Y, 208, 96, "Kestrel", not hand) + choice(CONTENT_X + 224, BODY_Y, 208, 96, "By hand", hand) +
           value_box(CONTENT_X + 448, BODY_Y, hw, "Temperature", "9.0 °C") +
           value_box(CONTENT_X + 448 + hw + 16, BODY_Y, hw, "Pressure • barometer" if hand and gnss else "Pressure", "1004.6 hPa"))
    y2 = BODY_Y + 112
    vals = "".join(value_box(CONTENT_X + i * (THIRD + 16), y2, THIRD, n, v) for i, (n, v) in
                   enumerate([("Humidity", "78 %"), ("Latitude • GNSS" if gnss else "Latitude • by hand", "45.0° S"), ("Density altitude", "-120 m")]))
    y3, ds = y2 + 112, BODY_H - 224
    dial = kit.panel(CONTENT_X, y3, ds, ds, lambda w, h: kit.wind_dial(w, readings))
    rx, rw = CONTENT_X + ds + 16, CONTENT_W - ds - 16
    count = "120 readings" if meter else "3 readings"
    in_use = value_box(rx, y3, rw, f"Wind in use • {count}", f"{kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s from {kit.WIND[2]}°")
    sh = ds - 224
    strip = box(rx, y3 + 112, rw, sh, kit.speed_strip(rw, sh, readings, joined=meter), kit.INFO_RING)
    sw = (rw - 32) // 3
    spans = "".join(choice(rx + i * (sw + 16), y3 + ds - 96, sw, 96, f"{m} min", m == 2) for i, m in enumerate((2, 5, 10)))
    extra = (("Wind meter", "live"),) if meter else (("GNSS", gnss),) if gnss else ()
    return screen(status_lines3(extra=extra) + title_of("Weather") + top + vals + dial + in_use + strip + spans)


def fit(words, size, w):
    """A name past its place, cut with … (35.9): data, not the station's own words."""
    if kit.plex_len(words, size) * 1.04 <= w:
        return words
    while words and kit.plex_len(words + "…", size) * 1.04 > w:
        words = words[:-1]
    return words.rstrip() + "…"


def list_rows(rows, top=BODY_Y):
    """A list's rows: (words, second line, ticked, open)."""
    out = ""
    for i, (w, sub, ticked, open_) in enumerate(rows):
        tick = f'<div style="flex:none;width:28px">{kit.CHECK if ticked else ""}</div>'
        inner = (f'<div style="height:100%;display:flex;align-items:center;gap:12px;padding:0 16px;'
                 f'box-sizing:border-box">{tick}<div style="min-width:0">'
                 f'{stacked([(fit(w, BODY, LIST_ROW_W - 88), BODY, "#fff"), (fit(sub, CAP, LIST_ROW_W - 88), CAP, CAPTION)], pad=0)}'
                 f'</div></div>')
        out += card(CONTENT_X, top + i * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H, inner,
                    CURRENT if open_ else kit.GREY)
    return out


def label(x, y, w, words, size=BODY, sub=""):
    lines = [(words, size, "#fff")] + ([(sub, CAP, CAPTION)] if sub else [])
    return box(x, y, w, LABEL_H, stacked(lines, pad=0, gap=0))


def rifles_framed():
    find = kit.find_box(CONTENT_X, BODY_Y, LIST_ROW_W, "6.5", "")
    shown = [r for r in kit.RIFLES if "6.5" in r[0]]
    rows = list_rows([(n, l, False, i == 0) for i, (n, l) in enumerate(shown)], top=BODY_Y + 112)
    vals = [("Velocity", "863 m/s"), ("Zero", "97 m"), ("Sight height", "48 mm"), ("Twist", "1:8 in, right"),
            ("Drag", "G7 0.311"), ("Bullet", "140 gr • 0.264 in")]
    detail = label(DX, BODY_Y, DW, "6.5cm-140-24", sub="from the Kestrel 5700 • 2 Dec")
    detail += "".join(value_box(DX + (i % 2) * (HALF + 16), BODY_Y + 88 + (i // 2) * 112, HALF, *v)
                      for i, v in enumerate(vals))
    acts = [("Remove", "", False), ("Add a rifle", "", False), ("Use this rifle", "", True)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Rifles") + find + rows + detail)


# Where a rifle comes from: a Kestrel, as on the unit (ADR-027 steps 5 and 6, its words), never typed (the owner,
# 2026-12-21). The station reads a Kestrel as a phone does, and plays a Kestrel 5700 for the Kestrel LiNK app.
def add_rifle_framed():
    rows = list_rows_([("Kestrel 5700", "With the phone app closed", "", False, ""),
                       ("Kestrel LiNK", "Sent from the phone", "", False, "")])
    return screen(status_lines3() + title_of("Add a rifle") + rows)


# The Kestrel's guns in its order as they arrive (about 3 s each), the one selected on it ticked at once; a gun with a
# kept rifle's name replaces it.
KESTREL_GUNS = [("6.5cm-147-24", "838 m/s • zero 100 m", True, True, "kept"),
                ("22-lapua-mm", "327 m/s • zero 50 m", True, False, ""),
                ("308-175-20", "830 m/s • zero 100 m", False, False, "kept"),
                ("243-105-24", "905 m/s • zero 100 m", False, False, "")]

def kestrel_read_framed():
    shown = KESTREL_GUNS[:LIST_FIT - 1]      # the guns as they arrive, the reading row under them: the rest scroll
    rows = list_rows_([(n, sub, TICK if ticked else "&nbsp;", open_, "") for n, sub, ticked, open_, _ in shown])
    reading = card(CONTENT_X, BODY_Y + len(shown) * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H,
                   stacked([("Reading the guns" + kit.WORKING, BODY, "#fff"), ("4 read", CAP, CAPTION)], pad=16), tap=False)
    reading += scroll_bar(CONTENT_X + LIST_W - SCROLL_W, BODY_Y, BODY_ACT_H, 0.0, LIST_FIT / (len(KESTREL_GUNS) + 1))
    vals = [("Velocity", "838 m/s"), ("Zero", "100 m"), ("Sight height", "48 mm"), ("Twist", "1:8 in, right"),
            ("Drag", "G7 0.315"), ("Bullet", "147 gr • 0.264 in")]
    detail = label(DX, BODY_Y, DW, "6.5cm-147-24", sub="selected on the Kestrel • replaces the kept one")
    detail += "".join(value_box(DX + (i % 2) * (HALF + 16), BODY_Y + 88 + (i // 2) * 112, HALF, *v)
                      for i, v in enumerate(vals))
    return screen(rail_actions([("Keep", "2 ticked", True)]) + status_lines3() + title_of("Kestrel 5700") + rows +
                  reading + detail)


# The station a Kestrel 5700 in the app's scan while this page is open, named as the unit names itself there.
def link_wait_framed():
    words = stacked([("In Kestrel LiNK, connect to", BODY, CAPTION), ("ELITE - 7654321", kit.HOLD, "#fff"),
                     ("Waiting for the phone" + kit.WORKING, BODY, "#fff")], pad=0, align="center", gap=16)
    return screen(rail_actions([("Stop", "", False)]) + status_lines3() + title_of("Kestrel LiNK") +
                  box(CONTENT_X, BODY_Y, CONTENT_W, BODY_H - 96, words))


def rifles_none_framed():
    """What is typed matches no rifle: the list says so in its place, and Show all clears what is typed."""
    n = len(kit.RIFLES)
    find = kit.find_box(CONTENT_X, BODY_Y, LIST_ROW_W, "6.8", "none")
    none = label(CONTENT_X + 20, BODY_Y + 112, LIST_ROW_W - 20, "No rifle matches “6.8”", sub=f"{n} rifles in all")
    acts = [("Add a rifle", "", False), ("Show all", f"{n} rifles", True)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Rifles") + find + none)


def remove_rifle_framed():
    page_ = rifles_framed()
    inner = page_[page_.index(">") + 1:page_.rindex("</div>")]
    return screen(f'<div style="position:absolute;inset:0;filter:blur(6px)">{inner}</div>'
                  f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.18)"></div>' +
                  ask("Remove 6.5cm-140-24?", "Remove"))


def change_framed():
    """Changing a stage at the match: each row named at its left, beside it."""
    lw = 176                                  # the rows' names
    x0 = CONTENT_X + lw + 16
    tw = (CONTENT_X + CONTENT_W - x0 - 64) // 5
    cap = lambda y, words: box(CONTENT_X, y, lw, 96, f'<div style="height:100%;display:flex;align-items:center;'
                                                      f'font-size:{CAP}px;color:{CAPTION}">{words}</div>')
    tgts = ""
    for i, (tid, r, _) in enumerate(kit.PORT):
        pulled = tid == "T5"
        words = stacked([(f"<s>{tid}</s>" if pulled else tid, VALUE, CAPTION if pulled else "#fff"),
                         ("pulled" if pulled else f"{r} m", CAP, CAPTION)], pad=16)
        tgts += card(x0 + i * (tw + 16), BODY_Y, tw, 96, words)
    chips = [("Position 1", "T1", 2, None), ("Position 2", "T2", 2, None), ("Position 3", "T3", 2, None),
             ("Position 4", "T4", 2, None), ("Position 5", "T4", 2, "T5")]
    y2 = BODY_Y + 112
    seq = "".join(kit.change_chip(x0 + i * (tw + 16), y2, tw, 96, *c, picked=i == 4) for i, c in enumerate(chips))
    y3 = y2 + 112
    bar = "".join(choice(x0 + i * 112, y3, 96, 96, t, picked=t == "T4") for i, t in enumerate(["T1", "T2", "T3", "T4"]))
    sx = x0 + 4 * 112 + 32
    bar += (card(sx, y3, 96, 96, centred("−", 40)) + box(sx + 96, y3, 88, 96, centred("2", 40)) +
            card(sx + 184, y3, 96, 96, centred("+", 40)))
    body = (cap(BODY_Y, "Pull a target") + tgts + cap(y2, "Shot order") + seq + cap(y3, "Position 5") + bar)
    acts = [("As printed", ""), ("Add a shot", "after 5"), ("Done", "")]
    return screen(actions(acts) + status_lines3() + title_of("Changing stage 4") + body)


def changed_framed():
    return stage_framed("again", pulled=("T5",)).replace("holds moved 0.2", "the change")


B4_TITLE = "35.4 Weather and wind"
def B4():
    return (title(B4_TITLE, "In 35.18's frame: the weather's source and values, the wind of the last ten minutes and "
                               "the wind in use; a wind meter is a link of its own.") +
            row(col(1280, frame_label("FROM A KESTREL: A READING NOW AND THEN"), weather_framed()), top=28) +
            row(col(1280, frame_label("FROM A WIND METER: EVERY SECOND"), weather_framed(meter=True)), top=48))


B5_TITLE = "35.5 Rifles"
def B5():
    return (title(B5_TITLE, "In 35.18's frame: the rifles a list found by typing, the open one's values beside it, "
                               "as its Kestrel sent them. A rifle comes from a Kestrel, as on the unit, and is changed "
                               "on the Kestrel and read again.") +
            row(rifles_framed(), top=28) +
            row(col(1280, frame_label("WHAT IS TYPED MATCHES NO RIFLE"), rifles_none_framed()), top=48) +
            row(col(1280, frame_label("ADD A RIFLE: FROM A KESTREL"), add_rifle_framed()), top=48) +
            row(col(1280, frame_label("FROM A KESTREL 5700: ITS GUNS AS THEY ARRIVE, THE SELECTED ONE TICKED"),
                    kestrel_read_framed()), top=48) +
            row(col(1280, frame_label("FROM KESTREL LiNK: THE STATION WAITS AS A KESTREL 5700"), link_wait_framed()),
                top=48) +
            row(col(1280, frame_label("REMOVE ASKS FIRST, THE RIFLE IN USE TOO"), remove_rifle_framed()), top=48))


B7_TITLE = "35.7 Changing a stage at the match"
def B7():
    return (title(B7_TITLE, "In 35.18's frame: a target pulled, its shots moved; then the stage, Send again.") +
            row(col(1280, frame_label("CHANGING IT"), change_framed()), top=28) +
            row(col(1280, frame_label("AFTER THE CHANGE"), changed_framed()), top=48))


# ---- 35.8 to 35.11 redrawn in 35.18's frame -----------------------------------------------------------------------------

KEY_PARTS = [("Enter", "what is ringed", "Presses it; a page opens with its next step ringed. In a field, keeps the "
                                        "value and goes to the next."),
             ("Esc", "the top row", "Back; in a field, puts the value back; in a dialog, Cancel."),
             ("Backspace", "a field", "Takes the last character; on the value held, all of it. With nothing typed into, Back."),
             ("Del", "a field", "Empties it. A field left empty gets its value back."),
             ("Tab", "content, actions", "From the content to its actions and back."),
             ("↑ ↓ ← →", "the content", "Rows, cards and choices; ← → step a choice, or the wind's clock."),
             ("0–9 − . +", "a field", "Type into the open field, where it stands; − and + step a stepper."),
             ("a–z", "a list", "Find in the list."),
             ("T H D W R S", "anywhere", "Targets, the resolver (its holds), the dope card, Weather, Rifles, Settings: the first page's places."),
             ("O", "anywhere", "On, off: what the status corner opens.")]

B8_TITLE = "35.8 The keys"
def B8():
    return (title(B8_TITLE, "The keyboard, its keys by what they do in 35.18's frame; while keys are pressed, the "
                               "ring shows where they act. A field is typed in place; the screen's numpad "
                               "opens only while the keyboard is missing.") +
            row(col(1290, kit.keyboard_drawing()), top=28) +
            row(col(1280, frame_label("WHILE KEYS ARE PRESSED: THE RING ON THE PAGE'S NEXT STEP"), stage_framed(ring=True)),
                top=40) +
            row(col(1280, frame_label("WHAT EACH KEY DOES, BY THE FRAME'S PART"), places_rows(KEY_PARTS)), top=40))


def _from_file(st):
    """A match file's stage as the frame's stage card takes it: (number, name, ranges, state, time)."""
    import match_render as mr
    words, look = mr.stage_state(st)
    words = {"Check range": "Bad range"}.get(words, words)        # the card is narrower than the file sheet's
    state = {"Ranges?": "find", "Drops ready": "drops"}.get(words, ("?" if look else "=") + words)
    n = st["number"] if st["number"] is not None else "–"
    cw = (CONTENT_W - 16 - SCROLL_W - 4 * 16) // 5 - 32           # the card's name place: two lines at 32 px
    cut, _ = mr.clamp(f"{n}  {st.get('name') or ''}", BODY, cw, lines=2)
    return (n, cut[len(f"{n}  "):], [t.get("_m") for t in st["targets"]] or [None], state, "")


def _targets_from_file(st):
    import match_render as mr
    return [(t["id"], t.get("_m"), (mr.widths(t) or [None])[0] or 100) for t in st["targets"]]


def load_page(name, sub, checks, refusal=None):
    rows = list_rows([(name, sub, False, True)])
    if refusal:
        detail = (label(DX, BODY_Y, DW, tag("Can not use this file", CAP), CAP) +
                  box(DX, BODY_Y + LABEL_H + 16, DW, 200,
                      f'<div style="font-size:{BODY}px;line-height:40px">{refusal}</div>'))
        acts = [("Remove", ""), ("New", "targets")]
    else:
        detail = label(DX, BODY_Y, DW, fit(name, BODY, DW), sub=sub)
        if len(checks) > 4:                  # the places above the actions: past them, how many more
            checks = checks[:3] + [(True, f"{len(checks) - 3} more to check", "")]
        for i, (ok, w, d) in enumerate(checks):
            detail += label(DX, BODY_Y + 88 + i * 88, DW, w if ok else tag(fit(w, CAP, DW - 32), CAP),
                            CAP if not ok else BODY, fit(d, CAP, DW))
        acts = [("Remove", ""), ("New", "targets"), ("Open", "")]
    return screen(actions(acts) + status_lines3(extra=(("Wi-Fi", "quiet"),)) + title_of("Targets") +
                  rows + detail)


B9_TITLE = "35.9 Extremes, bad input and exceptions"
def B9():
    import match_render as mr
    ext = pathlib.Path(__file__).parent / "extremes"
    forty, _, _ = mr.load(ext / "forty_stages.json")
    huge, _, _ = mr.load(ext / "huge_stage.json")
    bad, cbad, _ = mr.load(ext / "badly_written.json")
    _, _, refused = mr.load(ext / "not_json.json")
    cant = next(st for st in bad["stages"] if st.get("_cant") and st["number"] is not None)
    big = huge["stages"][0]
    cant_words = box(CONTENT_X, BODY_Y, CONTENT_W, 2 * LABEL_H,
                     stacked([(tag("Can't be planned", CAP), CAP, "#fff"), (cant["_cant"], BODY, "#fff")], pad=0, gap=8))
    bad_cards = [_from_file(st) for st in bad["stages"]]
    nxt = next(st for st in bad["stages"] if not st.get("_cant"))
    cells = [("Forty stages: the rows scroll",
              match_framed([_from_file(st) for st in forty["stages"]], fit(forty["match"]["name"], BODY, TITLE_W - 24),
                           20, (f"Next: stage {forty['stages'][21]['number']}", fit(forty['stages'][21].get('name', ''), CAP, 180)))),
             (f"A stage of {len(big['targets'])} targets: the table scrolls, past the rifle a tag",
              stage_framed("send", _targets_from_file(big), mr.stage_title(big))),
             ("A file written badly: each card says what its stage lacks",
              match_framed(bad_cards, fit(bad["match"]["name"], BODY, TITLE_W - 24), 0,
                           (f"Next: stage {nxt['number']}", fit(nxt.get("name", ""), CAP, 180)))),
             ("Its checks, on Targets", load_page("badly_written.json", f"{len(bad['stages'])} stages", cbad)),
             ("One stage it can't plan; the rest still works",
              stage_framed("change", [], mr.stage_title(cant), extra=cant_words, table=False)),
             ("A file cut short: refused, nothing changed",
              load_page("not_json.json", "can't be used", [], refusal=refused)),
             ("The rifle's link down, the battery low: said where they are",
              stage_framed("nolink", rifle="off", battery=12))]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:16px 40px;width:1280px">'
            f'{"".join(kit._half(t, scr) for t, scr in cells)}</div>')
    return (title(B9_TITLE, "In 35.18's frame, from match files made to break it: more than a page holds scrolls, "
                               "past the rifle's reach is a tag, a bad file says what it lacks where it lacks it.") +
            row(col(1280, grid), top=28))


NOTES_W = CONTENT_W - ACT_W - 16
STAGE_NOTES = "Sling on before the buzzer. Two hits a port, breathe between them, then left to the post."


def notes_words(words, size=None, w=NOTES_W - 40):
    """At the words' size when two lines hold them, else smaller."""
    size = size or (BODY if kit.plex_len(words, BODY) <= 1.9 * w else CAP)
    return (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;box-sizing:border-box;'
            f'font-size:{size}px;line-height:{32 if size == CAP else 38}px">{words}</div>')


def notes_box(words="", typing=False):
    """The shooter's own words beside Done: a box with its name while empty, two lines of them as they stand."""
    if typing:
        return kit.input_box(CONTENT_X, ACT_Y, NOTES_W, "", words, typing=True)
    return card(CONTENT_X, ACT_Y, NOTES_W, ACT_H, notes_words(words) if words else
                notes_words(f'<span style="color:{CAPTION}">Notes</span>', BODY))


def plan_framed(way="once", notes="", typing=False):
    ways = list_rows([(label_, kit.way_facts(key), key == way, key == way) for label_, key in kit.WAYS])
    steps = kit.plan_steps(way)
    first = next((d for _, _, d, _ in steps if d is not None), None)
    before = value_box(CONTENT_X, BODY_Y + 3 * 112, LIST_ROW_W, "Before the start",
                       f"Dial {kit.up_words(first)}" if first is not None else "Turret at zero")
    cols, out, rows_on = [64, 208, 160, DW - 432], "", {}
    step, h = 92, 80                          # five shots above the actions
    assert len(steps) * step - (step - h) <= BODY_ACT_H
    for i, (tid, r, dial, hold) in enumerate(steps):
        y = BODY_Y + i * step
        e, w_, _ = kit.holds_text(r)
        letter = rows_on.setdefault((hold, w_), chr(ord("A") + len(rows_on)))
        turret = f"Dial {kit.up_words(dial)}" if dial is not None else f'<span style="color:{CAPTION}">stays</span>'
        cells = [stacked([(letter, VALUE, "#fff")], pad=16),
                 stacked([(f"{tid} ×2 • {r} m", BODY, "#fff"), (f"dope {e} • {w_}", CAP, CAPTION)], pad=8, gap=0),
                 stacked([(turret, BODY, "#fff")], pad=8),
                 stacked([(f"{kit.hold_words(hold)} • {w_}", VALUE, "#fff" if hold else CAPTION)], pad=8)]
        xs = [DX + sum(cols[:k]) for k in range(4)]
        out += box(DX, y, DW, h, "", kit.INFO_RING) + "".join(box(xs[k], y, cols[k], h, c) for k, c in enumerate(cells))
    return screen(rail_actions([("Done", "", True)]) + status_lines3() + title_of("How to shoot stage 3") +
                  ways + before + out + notes_box(notes, typing))


B10_TITLE = "35.10 How to shoot: the shooter's plan, on the dope"
def B10():
    return (title(B10_TITLE, "In 35.18's frame: the three ways a list, the one picked open and ticked; each shot "
                                "beside it, its dial or its hold. Beside Done, the shooter's own notes.") +
            row(plan_framed(), top=28) +
            row(col(1280, frame_label("NOTES TYPED: THE KEYBOARD'S, OR THE SCREEN'S WHILE IT IS MISSING (35.18)"),
                    plan_framed(notes="Sling on before the buz", typing=True)), top=48) +
            row(col(1280, frame_label("KEPT: AT MOST 200 CHARACTERS, SHOWN ON THE STAGE TOO"), plan_framed(notes=STAGE_NOTES)),
                top=48))


def looks_row():
    w = ACT_W
    looks = [("The ring", "the keys' place, only while keys are pressed",
              card(8, 8, w, 96, centred("Targets", BODY)) + box(8, 8, w, 96, "", RING)),
             ("The pale fill", "the open row: where you are", card(8, 8, 300, 96, centred("T2  135 m", BODY), CURRENT)),
             ("A tick", "chosen or in use: a shape, not a colour", choice(8, 8, w, 96, "2 min", True)),
             ("A yellow tag", "look here: something is missing or moved",
              box(8, 8, 300, 96, centred(tag("Range?", BODY), BODY))),
             ("Red", "Confirm, for what can't be undone", card(8, 8, w, 96, centred("Confirm", BODY, kit.ON), kit.DANGER)),
             ("Running dots", "work under way, never a fill", send_card(8, 8, "waiting")),
             ("A switch", "on or off: where its knob stands; the whole row is touched",
              box(28, 28, 104, 56, switch(True)) + box(164, 28, 104, 56, switch(False))),
             ("A link's icon", "grey, slashed: off; orange: on; green, waves: messages flowing",
              box(20, 2, 280, 108, kit.link_line("Rifle", "off") + kit.link_line("Rifle", "quiet") +
                  kit.link_line("Kestrel", "live")))]
    return '<div style="display:flex;flex-wrap:wrap;gap:20px 18px">' + "".join(kit._swatch(*l) for l in looks) + "</div>"


def motion_framed():
    dots = lambda k: (' <span style="letter-spacing:2px">' + "".join(
        f'<span style="opacity:{1 if i == k else 0.25}">•</span>' for i in range(3)) + "</span>")
    w = ACT_W
    wait = [(f"{t} ms", card(8, 8, w, 96, centred("Waiting" + dots(k), BODY, "#fff", "Rifle: swipe up, then Pull", CAPTION, CAP)))
            for k, t in enumerate((0, 400, 800))]
    tick = lambda o: kit.CHECK.replace("<svg", f'<svg style="display:inline;vertical-align:-3px;opacity:{o}"')
    landed = [(t, card(8, 8, w, 96, centred(f"{tick(o)} On the rifle", BODY, "#fff", "since 08:42", CAPTION, CAP)))
              for t, o in (("Pull: 0 ms", 0), ("120 ms", 0.6), ("200 ms", 1))]
    cell = lambda a: box(8, 32, 300, 48, f'<div style="position:absolute;inset:0;background:{CURRENT};opacity:{a}"></div>'
                                         f'<div style="position:relative;height:100%;display:flex;align-items:center;'
                                         f'padding-left:16px;font-size:{VALUE}px">U1.4&nbsp;&nbsp;R0.7</div>')
    moved = [(f"{t} ms", cell(a)) for t, a in ((0, 1), (200, 0.5), (400, 0))]
    return (kit._frames("Waiting for Pull: the dots run, so the wait reads as work, not as stuck", wait) +
            kit._frames("Pull pressed: the tick draws in, once", landed) +
            kit._frames("A hold the wind moved, unasked: its row lights and fades, so the change is seen", moved))


B11_TITLE = "35.11 States and motion"
def B11():
    return (title(B11_TITLE, "One look for each state, at 35.18's sizes, and motion only where it tells something "
                                "that would otherwise be missed.") +
            row(looks_row(), top=28) + row(motion_framed(), top=32))


# ---- 35.12 to 35.17 redrawn in 35.18's frame ----------------------------------------------------------------------------

def stepper(x, y, value, w_value=STEP_VALUE):
    """35.18's stepper: minus, the value, plus."""
    return (card(x, y, STEP_KEY, 96, centred("−", 40)) +
            box(x + STEP_KEY + 16, y, w_value, 96, centred(value, VALUE), kit.INFO_RING) +
            card(x + STEP_KEY + 16 + w_value + 16, y, STEP_KEY, 96, centred("+", 40)))


def caption_at(x, y, w, words, h=96):
    return box(x, y, w, h, f'<div style="height:100%;display:flex;align-items:center;font-size:{BODY}px">{words}</div>')


def table_at(x, y, cols, rows, visible):
    """35.18's table at any width: a header that stays, rows of 48, read; a scroll bar when rows are past view.
    cols: (name, width); rows: lists of (text, size, colour)."""
    w = sum(cw_ for _, cw_ in cols)
    cell = lambda cw_, inner: (f'<div style="flex:none;width:{cw_}px;padding-left:16px;box-sizing:border-box;'
                               f'white-space:nowrap">{inner}</div>')
    out = box(x, y, w, TABLE_HEAD_H, f'<div style="height:100%;display:flex;align-items:center;font-size:{CAP}px;'
                                      f'color:{CAPTION}">{"".join(cell(cw_, n) for n, cw_ in cols)}</div>')
    for i, r in enumerate(rows[:visible]):
        cells = "".join(cell(cw_, f'<span style="font-size:{sz}px;color:{c}">{t}</span>') for (_, cw_), (t, sz, c)
                        in zip(cols, r))
        out += box(x, y + TABLE_HEAD_H + 8 + i * TABLE_ROW_H, w, TABLE_ROW_H,
                   f'<div style="height:100%;display:flex;align-items:center;line-height:44px">{cells}</div>',
                   "border-bottom:2px solid #424242;box-sizing:border-box")
    if len(rows) > visible:
        out += scroll_bar(x + w + 16, y + TABLE_HEAD_H + 8, visible * TABLE_ROW_H, 0.0, visible / len(rows))
    return out


def disc(n, colour="#fff"):
    return (f'<div style="flex:none;width:44px;height:44px;border-radius:22px;background:{colour};color:#121214;'
            f'font-size:26px;font-weight:600;display:flex;align-items:center;justify-content:center">{n}</div>')


def list_rows_(rows, top=BODY_Y, scrolled=None):
    """A list's rows, each (words, second line, lead, open, end): lead a tick or a disc, end a tag at the right."""
    out = ""
    for i, (w, sub, lead, open_, end) in enumerate(rows):
        lead_ = f'<div style="flex:none;width:44px">{lead}</div>' if lead else ""
        end_ = f'<div style="flex:none">{end}</div>' if end else ""
        room = LIST_ROW_W - 40 - (56 if lead else 0) - (140 if end else 0)
        w_ = w if "<" in w else fit(w, BODY, room)
        inner = (f'<div style="height:100%;display:flex;align-items:center;gap:12px;padding:0 16px;'
                 f'box-sizing:border-box">{lead_}<div style="flex:1;min-width:0">'
                 f'{stacked([(w_, BODY, "#fff")] + ([(sub if "<" in sub else fit(sub, CAP, room), CAP, CAPTION)] if sub else []), pad=0)}'
                 f'</div>{end_}</div>')
        out += card(CONTENT_X, top + i * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H, inner,
                    CURRENT if open_ else kit.GREY)
    if scrolled:
        out += scroll_bar(CONTENT_X + LIST_W - SCROLL_W, BODY_Y, BODY_ACT_H, *scrolled)
    return out


TICK = kit.CHECK
SETTINGS_ROWS = [("Links", "rifle, Kestrel, timer"), ("Wi-Fi", "for match files"),
                 ("Screen", "light • 80%"), ("This station", "name, time, version")]


def settings_framed(open_, detail, acts=(), rows=SETTINGS_ROWS, scrolled=None, extra=()):
    lst = list_rows_([(w, s, "", w == open_, "") for w, s in rows[:5]], scrolled=scrolled)
    return screen(rail_actions(acts) + status_lines3(extra=(("Wi-Fi", "quiet"), *extra)) + title_of("Settings") + lst + detail)


def links_detail():
    out = ""
    for i, (n, st, words) in enumerate([("Rifle", "quiet", "HUD-1234567 • linked"),
                                        ("Kestrel", "live", "Kestrel 5700 • readings now"),
                                        ("Timer", "off", "none paired")]):
        y = BODY_Y + i * 112
        out += box(DX, y, DW, 96, f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 20px">'
                                  f'{kit.link_line(n, st)}<div style="flex:1"></div>'
                                  f'<div style="font-size:{CAP}px;color:{CAPTION}">{words}</div></div>', kit.INFO_RING)
    return out


def screen_keys_detail():
    sv = 208
    lw = DW - (2 * STEP_KEY + sv + 32)
    return (choice(DX, BODY_Y, HALF, 96, "Light", True) + choice(DX + HALF + 16, BODY_Y, HALF, 96, "Dark") +
            kit.field_row(DX, BODY_Y + 112, DW, 96, "Skin", "Standard") +
            caption_at(DX, BODY_Y + 224, lw, "Brightness") + stepper(DX + lw, BODY_Y + 224, "80%", sv) +
            caption_at(DX, BODY_Y + 336, lw, "Sleep after") + stepper(DX + lw, BODY_Y + 336, "5 min", sv))


def station_detail():
    return (value_box(DX, BODY_Y, DW, "Name • on Wi-Fi", "STATION-3F2A") +
            value_box(DX, BODY_Y + 112, DW, "Date and time • from the Kestrel", "18 Dec 21:40") +
            value_box(DX, BODY_Y + 224, DW, "Version • the newest", "0.4.2"))


B12_TITLE = "35.12 Settings"
def B12():
    return (proposal(B12_TITLE, "In 35.18's frame: the station's own settings a list, the open one beside it; the "
                                "rifle's unit keeps its own.") +
            row(settings_framed("Links", links_detail(), [("Pair", "a new link", False), ("Forget", "a link…", False)]),
                top=28) +
            row(col(1280, frame_label("SCREEN"), settings_framed("Screen", screen_keys_detail())),
                top=48) +
            row(col(1280, frame_label("THIS STATION"),
                    settings_framed("This station", station_detail(), [("Check", "for an update", False)])), top=48))


def dope_card_framed():
    fw = (CONTENT_W - 48) // 4
    fields = "".join(card(CONTENT_X + i * (fw + 16), BODY_Y, fw, 96, stacked([(c, CAP, CAPTION), (v, VALUE, "#fff")], pad=20))
                     for i, (c, v) in enumerate([("From", "50 m"), ("To", "300 m"), ("Step", "25 m"), ("Wind", "2 m/s")]))
    winds = (1, 2, 3, 4)
    cols = [("Range", 200), ("Elevation, mil", 200)] + [(f"{v} m/s across", (CONTENT_W - 32 - 400) // 4) for v in winds]
    rows = [[(f"{r} m", BODY, "#fff"), (kit.up_words(kit.elev(r)), VALUE, "#fff")] +
            [(f"{kit.wind_hold(r, v):.1f}", BODY, "#fff") for v in winds] for r in range(50, 301, 25)]
    visible = (BODY_ACT_H - 112 - TABLE_HEAD_H - 8) // TABLE_ROW_H
    rail_ = actions([("Save", "to print"), ("Send", "wind 2 m/s")])
    return screen(rail_ + status_lines3() + title_of(f"Dope card • {kit.RIFLE}") + fields +
                  table_at(CONTENT_X, BODY_Y + 112, cols, rows, visible))


B13_TITLE = "35.13 The dope card"
def B13():
    return (built(B13_TITLE, "The rifle's holds for many ranges, with the wind across, as a printed range card has them: sent to "
                             "the rifle for one wind, or saved as a page to print.") +
            row(dope_card_framed(), top=28))


def route_rows(route, open_=None):
    rl = reloads(route)
    return [(PLACES[n], (f'{tag("Reload first", CAP, pad=8)} • ' if rl.get(n) else "  ".join(ts) + " • ") +
             f"{sum(shots(t) for t in ts)} rounds", disc(n), n == open_, "") for n, _, ts in route]


def bay_panel(route=ROUTE, here=None):
    return kit.panel(DX, BODY_Y, DW, BODY_ACT_H, lambda w, h: bay(w, h, route, here))


def mag_row(route, typing=False):
    """The list's last row: the magazine's rounds, and what the plan asks of it."""
    total = sum(shots(t) for _, _, ts in route for t in ts)
    return (f"Magazine {MAG}", f"{total} rounds • {len(reloads(route))} reload", "", typing, "")


def ipsc_framed():
    acts = [("Walk it", "step by step", True), ("Plans", "A of 2", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Stage 2 • Medium course") +
                  list_rows_(route_rows(ROUTE) + [mag_row(ROUTE)]) + bay_panel())


def plans_framed():
    rows = [(f"{k}  {n}", f"4 places • 1 reload • {t}", TICK if k == "A" else "", k == "B", "") for k, n, _, t, _ in PLANS]
    acts = [("Use this plan", "", True), ("Make my own", "from B", False)]
    why = box(CONTENT_X, BODY_Y + 3 * 112 + 8, LIST_ROW_W, 120,
              f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{PLANS[1][4]}</div>')
    return screen(rail_actions(acts) + status_lines3() + title_of("Plans • Stage 2") + list_rows_(rows) + why +
                  bay_panel(ROUTE_B))


def own_framed():
    """The shooter's own, half made: the open place in the drawing's colour, what no place takes yet ringed."""
    route = [ROUTE[0], (ROUTE[1][0], ROUTE[1][1], ROUTE[1][2][:2])]
    rows = [(f"Place {n}", "  ".join(ts) + f" • {sum(shots(t) for t in ts)} rounds", disc(n), n == "2", "") for n, _, ts in route]
    left = [t for t in TARGETS if not any(t in ts for _, _, ts in route)]
    acts = [("Done", f"{len(left)} targets left", True), ("Remove", "place 2", False), ("Reload", "before place 2", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("My plan • Stage 2") +
                  label(CONTENT_X, BODY_Y, LIST_ROW_W, "Tap its targets", BODY, "or the ground, for the next place") +
                  list_rows_(rows, top=BODY_Y + 88) +
                  kit.panel(DX, BODY_Y, DW, BODY_ACT_H, lambda w, h: bay(w, h, route, "2", ringed=left)))


def walk_framed(step=1):
    n, _, ts = ROUTE[step]
    nxt = ROUTE[step + 1][0]
    fired = sum(shots(t) for _, _, tt in ROUTE[:step + 1] for t in tt)
    big = (f'<div style="font-size:48px;line-height:58px">{PLACES[n]}</div>'
           f'<div style="font-size:48px;line-height:58px">{"  ".join(ts)}</div>'
           f'<div style="font-size:{BODY}px;line-height:40px;margin-top:16px">{sum(shots(t) for t in ts)} rounds here</div>'
           f'<div style="font-size:{BODY}px;line-height:40px">{MAG - fired} left in the magazine</div>'
           f'<div style="font-size:{BODY}px;line-height:44px;margin-top:16px">Then {tag("reload", BODY)}</div>'
           f'<div style="font-size:{BODY}px;line-height:40px">on the way to {nxt}</div>')
    acts = [("Next", f"{nxt}, the {PLACES[nxt].lower()}", True), ("Previous", f"{ROUTE[step - 1][0]}, the start box", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of(f"Walk it • place {step + 1} of 4") +
                  box(CONTENT_X, BODY_Y, LIST_W, BODY_ACT_H, big) + bay_panel(here=n))


B14_TITLE = "35.14 An IPSC stage: the plan, with the agent's help"
def B14():
    return (built(B14_TITLE, "A stage with a drawing and no ranges: its places a list beside its drawing, the magazine the "
                             "last row; the plans, one picked; the walk a place at a time; and the shooter's own, made by "
                             "touch on the drawing.") +
            row(ipsc_framed(), top=28) +
            row(col(1280, frame_label("THE AGENT'S PLANS"), plans_framed()), top=48) +
            row(col(1280, frame_label("MY OWN: A TOUCH ON THE GROUND IS A PLACE, ON A TARGET SHOOTS IT FROM THERE"), own_framed()), top=48) +
            row(col(1280, frame_label("WALK IT: A PLACE AT A TIME"), walk_framed()), top=48))


def squad_framed():
    rows = [(n, line, "", n == "Alex", "") for n, line, _ in SQUAD[:2]] + [("Jo", "", "", False, ""), ("Me", "", "", False, "")]
    sw = 2 * STEP_KEY + 32 + 240
    detail = (kit.field_row(DX, BODY_Y, DW, 96, "Time", "88.15 s") + caption_at(DX, BODY_Y + 112, DW - sw, "Hits") +
              stepper(DX + DW - sw, BODY_Y + 112, "7 of 10"))
    acts = [("Next: Sam", "to shoot", True), ("Add", "a shooter", False), ("Time again", "asks first", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Squad • Stage 4") + list_rows_(rows) + detail)


def running_framed():
    big = box(CONTENT_X, BODY_Y, CONTENT_W, 220, stacked([("Sam", BODY, CAPTION), ("47.5", 140, "#fff")], align="center", pad=0))
    part = CONTENT_W * 47.5 / 120
    bar = (box(CONTENT_X, BODY_Y + 236, CONTENT_W, 12, "", f"background:{kit.GREY};border-radius:6px;") +
           box(CONTENT_X, BODY_Y + 236, part, 12, "", "background:#fff;border-radius:6px;") +
           box(CONTENT_X, BODY_Y + 256, CONTENT_W, 32,
               f'<div style="text-align:right;font-size:{CAP}px;color:{CAPTION}">120 s</div>'))
    stop = action(CONTENT_X, BODY_Y + 312, CONTENT_W, BODY_H - 312, "Stop")
    return screen(status_lines3() + title_of("Sam • Stage 4") + big + bar + stop)


def score_framed():
    vw_, step = 220, 2 * STEP_KEY + 220
    zones = "".join(stepper(CONTENT_X + (i // 3) * (step + 72), BODY_Y + (i % 3) * 112,
                            f'<span style="font-size:{BODY}px">{z}</span>&nbsp;&nbsp;{n}', vw_)
                    for i, (z, n) in enumerate(ZONES))
    px = CONTENT_X + 2 * (step + 72)
    power = (choice(px, BODY_Y, CONTENT_X + CONTENT_W - px, 96, "Minor", True) +
             choice(px, BODY_Y + 112, CONTENT_X + CONTENT_W - px, 96, "Major"))
    vw = (CONTENT_W - 48) // 4
    vals = "".join(value_box(CONTENT_X + i * (vw + 16), BODY_Y + 344, vw, c, v) for i, (c, v) in
                   enumerate([("Points", "95"), ("Time", "16.82 s"), ("Hit factor", "5.6480"), ("Hits and misses", "24 of 24")]))
    return screen(rail_actions([("Done", "next is Jo", True)]) + status_lines3() + title_of("Sam • Stage 2") + zones + power + vals)


B15_TITLE = "35.15 The squad: times, hits and scores"
def B15():
    return (built(B15_TITLE, "The squad a list beside the open shooter's run; the run by the station's own clock, or its "
                             "time typed; an IPSC run scored by zones. The shot timer's link, with each shot as it hears it, "
                             "comes with a later ADR.") +
            row(squad_framed(), top=28) +
            row(col(1280, frame_label("A RUN: THREE SECONDS, A BEEP, THE CLOCK; A BEEP AGAIN AT THE STAGE'S TIME"), running_framed()), top=48) +
            row(col(1280, frame_label("AN IPSC RUN SCORED"), score_framed()), top=48))


def calls_framed():
    rows = [(f"{t}  {r} m", call + (f" {by}" if by else ""), "", t == "T3", "") for t, r, call, by in CALLS]
    cw_ = (DW - 32) // 3
    detail = ("".join(choice(DX + i * (cw_ + 16), BODY_Y, cw_, 96, c, c == "Low") for i, c in
                      enumerate(("Hit", "Low", "High"))) +
              kit.field_row(DX, BODY_Y + 112, DW, 96, "By", "0.1 mil", typing=True))
    return screen(rail_actions([("Done", "", True), ("Truing", "15 calls", False)]) + status_lines3() +
                  title_of("The calls • Stage 4") + list_rows_(rows) + detail)


def trued_framed():
    vals = (value_box(CONTENT_X, BODY_Y, LIST_ROW_W, "The calls fit", "312 m/s  −7") +
            value_box(CONTENT_X, BODY_Y + 112, LIST_ROW_W, "Calls", "15 on 4 stages") +
            label(CONTENT_X + 16, BODY_Y + 224, LIST_ROW_W - 16, "Enough to go by", BODY, "sure to about 2 m/s"))
    acts = [("Keep 312 m/s", "was 319 m/s", True), ("Not now", "", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of(f"Truing • {kit.RIFLE}") + vals +
                  kit.panel(DX, BODY_Y, DW, BODY_ACT_H, lambda w, h: calls_chart(w, h)))


def guided_framed():
    steps = "".join(label(CONTENT_X, BODY_Y + i * 112, LIST_ROW_W, w, BODY, sub) for i, (w, sub) in
                    enumerate([("1  Shoot at 760 m", "far enough to tell"), ("2  Hold U7.4 mil", "no wind, or a hold for it"),
                               ("3  Say where the group went", "low or high, and by how much")]))
    q = (HALF - 16) // 2
    detail = (kit.field_row(DX, BODY_Y, DW, 96, "Range", "760 m") + choice(DX, BODY_Y + 112, q, 96, "Low", True) +
              choice(DX + q + 16, BODY_Y + 112, q, 96, "High") +
              kit.field_row(DX + HALF + 16, BODY_Y + 112, HALF, 96, "By", "0.3 mil", typing=True) +
              value_box(DX, BODY_Y + 224, DW, "The velocity it fits", "851 m/s  −12"))
    acts = [("Keep 851 m/s", "was 863 m/s", True), ("Not now", "", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("True the velocity • 6.5cm-140-24") + steps + detail)


B16_TITLE = "35.16 Truing from hits"
def B16():
    return (built(B16_TITLE, "The calls a list, the open one's call beside it; over a match, what the calls fit; at one "
                             "range, guided, from the rifle's page. Never used without Keep, and kept beside the Kestrel's "
                             "record, which stays as it is.") +
            row(calls_framed(), top=28) +
            row(col(1280, frame_label("OVER THE MATCH: WHAT THE CALLS SAY"), trued_framed()), top=48) +
            row(col(1280, frame_label("AT ONE RANGE, GUIDED"), guided_framed()), top=48))


def rifle_life_framed():
    find = kit.find_box(CONTENT_X, BODY_Y, LIST_ROW_W, "", "")
    rows = list_rows_([(kit.RIFLE, "1,842 rounds • .22 LR", TICK, True, ""),
                       ("6.5cm-140-24", "6.5 Creedmoor • 2 Dec", "", False, "")], top=BODY_Y + 112)
    vals = [("Velocity", "312 m/s"), ("Zero", "50 m"), ("Rounds", "1,842"), ("Barrel", "61% of 3,000")]
    detail = label(DX, BODY_Y, DW, kit.RIFLE, sub="trued 18 Dec, from a match's calls")
    detail += "".join(value_box(DX + (i % 2) * (HALF + 16), BODY_Y + 88 + (i // 2) * 112, HALF, *v)
                      for i, v in enumerate(vals))
    acts = [("Remove", "", False), ("Add a rifle", "", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Rifles") + find + rows + detail)


def match_record_framed():
    rows = [(f"{n}  {name}", f"{t} • {hits}", "", n == "4", "") for n, name, t, _, hits in SHOT]
    _, _, t, wind, hits = SHOT[3]
    detail = (value_box(DX, BODY_Y, HALF, "Pulled", t) + value_box(DX + HALF + 16, BODY_Y, HALF, "Hits", hits) +
              value_box(DX, BODY_Y + 112, DW, "Wind then, m/s", wind))
    return screen(rail_actions([("Save", "to the card", False)]) + status_lines3() + title_of("The match, as shot") +
                  list_rows_(rows) + detail)


def squad_update_framed():
    rows = SETTINGS_ROWS[:4] + [("The squad's units", "3 near the station")] + SETTINGS_ROWS[4:]
    units = [("HUD-1234567", "1.9.0 • the newest", False), ("HUD-2345678", "1.7.2", True), ("HUD-3456789", "1.8.1", True)]
    detail = "".join(value_box(DX, BODY_Y + i * 112, DW, n, v + (f"&nbsp; {tag('older', CAP)}" if old else ""))
                     for i, (n, v, old) in enumerate(units))
    return settings_framed("The squad's units", detail, [("Update", "the two older", True)], rows=rows,
                           scrolled=(0.0, 5 / 6))


B17_TITLE = "35.17 Ideas: the rifle's rounds, the match as shot, the squad's updates"
def B17():
    return (proposal(B17_TITLE, "Ideas, in 35.18's frame: each a small step on a page that exists.") +
            row(rifle_life_framed(), top=28) +
            row(col(1280, frame_label("THE MATCH, AS SHOT"), match_record_framed()), top=48) +
            row(col(1280, frame_label("THE SQUAD'S UNITS UPDATED FROM THE STATION"), squad_update_framed()), top=48))


# ---- 35.0 the menu tree, in 35.18's frame ----------------------------------------------------------------------------

def rail_of(*acts, main=None):
    """A page's actions in the tree, in the row's order: the one ringed as it opens last, in orange."""
    acts = [a for a in acts if a != main] + ([main] if main else [])
    return kit.tch(*acts, d=main, note=None)


tn, ttree = kit.tn, kit.ttree

FIRST_TREE = ttree(
    "The first page • Planning station",
    tn("Targets", rail_of("Rename", "Remove", "New", "Matchbook", "Open", main="Open") +
       kit.tch(note="the matches and the lists by hand, the picked one's contents beside them"),
       tn("A match", rail_of("Next: stage n", "Squad", main="Next: stage n"),
          tn("A stage", rail_of("Change", "Ranges", "How to shoot", "Send", main="Send") +
             kit.tch(note="the dope a table; once on the rifle, the run takes How to shoot's place"),
             tn("How to shoot", rail_of("Done", main="Done") + kit.tch(note="the three ways a list; Notes") , k="page",
                board="35.10"),
             tn("Ranges", rail_of("Next", "Aim", "North", main="Next") +
                kit.tch(note="the targets and the wind a list; a range typed in its row"),
                tn("Aim", rail_of("Set", main="Set"), k="page"),
                tn("North", rail_of("Set", main="Set") + kit.tch(note="Rifle · Bearing"), k="page"),
                k="page", board="35.3"),
             tn("Change the stage", rail_of("Done", "Add a shot", "As printed", main="Done"), k="page", board="35.7"),
             tn("The calls", rail_of("Done", "Truing", main="Done") + kit.tch(note="once it is on the rifle"),
                tn("Truing", rail_of("Keep", "Not now", main="Keep"), k="page"),
                k="page", cond=True, board="35.16"),
             tn("Matchbook", kit.tch(note="what the matchbook prints wrong; a tap ticks one settled. Also from Targets"), k="page",
                cond=True, board="35.32"),
             k="page", board="35.2"),
          tn("An IPSC stage", rail_of("Walk it", "Plans", main="Walk it"),
             tn("Walk it", rail_of("Next", "Previous", main="Next"), k="page"),
             tn("Plans", rail_of("Use this plan", "Make my own", main="Use this plan"),
                tn("My plan", rail_of("Done", "Remove", "Reload", main="Done") + kit.tch(note="made on the drawing"), k="page"), k="page"),
             k="page", cond=True, board="35.14"),
          tn("Squad", rail_of("Start", "Add a shooter", "Time again", main="Start") + kit.tch(note="on the stage being shot"),
             tn("The clock", rail_of("Stop", main="Stop"), k="page"),
             tn("The score", rail_of("Done", main="Done") + kit.tch(note="IPSC's zones"), k="page", cond=True),
             k="page", board="35.15"),
          tn("The match, as shot", rail_of("Save") + kit.tch(note="the stages a list, the open one's wind and hits"),
             k="todo", board="35.17 proposal"),
          k="page", board="35.1"),
       tn("A list by hand", rail_of("Remove", "Add", "The calls", "Send", main="Send") + kit.tch(note="ranges, plates, one wind"),
          k="page", board="35.30"),
       tn("New targets", rail_of("Start a list", main="Start a list") + kit.tch(note="or an agent, from a match book"), k="page",
          board="35.30"),
       k="root", board="35.30"),
    tn("Resolver", kit.tch("Now", "What if", note="one target; also from a target's Holds, filled in"),
       tn("Angle", rail_of("Level", "Set", main="Set") + kit.tch(note="by the station's own tilt"), k="page"),
       k="root", board="35.29"),
    tn("Dope card", rail_of("Send", "Save", main="Send") + kit.tch(note="From · To · Step · Wind above the table"),
       k="page", board="35.13"),
    tn("Weather", kit.tch("Kestrel", "By hand", note="the values; the wind's dial; in use over 2 · 5 · 10 min"),
       k="root", board="35.4"),
    tn("Rifles", rail_of("Remove", "Add a rifle", "Use this rifle", main="Use this rifle") +
       kit.tch(note="found by typing; the open one's values beside it, as its Kestrel sent them"),
       tn("Add a rifle", kit.tch("Kestrel 5700", "Kestrel LiNK"),
          tn("Kestrel 5700", rail_of("Keep", main="Keep") + kit.tch(note="its guns as they arrive; tap to tick"), k="page"),
          tn("Kestrel LiNK", rail_of("Stop") + kit.tch(note="waits as a Kestrel 5700 for the phone"), k="page"),
          k="page"),
       tn("True it", rail_of("Keep", "Not now", main="Keep") + kit.tch(note="from one range, guided"),
          k="page", board="35.16"),
       tn("From the Xero", rail_of("Use its velocity", "Back to the Kestrel’s", main="Use its velocity") +
          kit.tch(note="its sessions as they arrive; once a Xero is paired"), k="page", cond=True, board="35.34"),
       tn("The log", kit.tch(note="matches, practice, truing, by date"), k="todo", board="35.17 proposal"),
       k="root", board="35.5"),
    tn("Settings", kit.tch(note="the groups a list, the open one beside it"),
       tn("Links", kit.tch(note="the rifle; the Kestrel"),
          tn("Link a rifle", kit.tch(note="those ready, a tap asks; also from a stage, before Send"), k="page", cond=True),
          tn("The rifle", rail_of("Forget") + kit.tch(note="its card, the stage on it"), k="page", cond=True),
          tn("The Kestrel", rail_of("Forget", "Another") + kit.tch(note="or those near, to pick from"), k="page"),
          tn("The Xero", rail_of("Forget") + kit.tch(note="or paired there, by a number on both"), k="page", board="35.34"),
          board="35.27"),
       tn("Wi-Fi", rail_of("Set up with a phone", "Add a network") +
          kit.tch(note="a switch; the networks heard: a tap joins one, its i opens its page"),
          tn("A network", rail_of("Join", "Forget", main="Join") + kit.tch(note="its password, Join by itself; a hidden "
                                                                               "one's name too"), k="page"),
          tn("Set up with a phone", kit.tch(note="its code, while the page is open"), k="page"), board="35.25"),
       tn("GNSS", kit.tch(note="a switch; the position, how good it is; with the GNSS module only"), cond=True, board="35.35"),
       tn("Screen", kit.tch("Light", "Dark", note="Skin; Brightness; Sleep after; Upside down")),
       tn("Sound", kit.tch(note="Volume")),
       tn("Power", rail_of("Switch off") + kit.tch(note="Charge at; USB-A power; Switch off after"), board="35.26"),
       tn("Motion sensor", rail_of("Calibrate"),
          tn("Compass", rail_of("Start") + kit.tch("Try again", "Save", "Done", note="as it goes"), k="page", cond=True,
             board="35.33")),
       tn("This station", kit.tch("Firmware", note="its name on the network; Agents on the network; Remote control"),
          tn("Date and time", rail_of("Set", main="Set"), k="page"), board="35.26"),
       tn("Applications", rail_of("Open the list") + kit.tch(note="the station closes, the loader's list opens"),
          board="35.24"),
       tn("The squad's units", rail_of("Update", main="Update"), k="todo", cond=True, board="35.17 proposal"),
       k="todo", board="35.12 proposal"))

EVERY_PAGE_TREE = ttree(
    "On every page",
    tn("The top row", kit.tch(note="Back, the page's name, then its status; the first page the status only")),
    tn("The status corner", kit.tch("Wi-Fi", "Bluetooth", "Kestrel", "GNSS", "Close", "Restart", "Switch off",
                                    note="shows the battery, each link, the keyboard only when it stops answering"),
       board="35.28"),
    tn("Actions", kit.tch(note="up to four, in a row at the content's foot; Enter presses the one ringed")),
    tn("Can't be undone", kit.tch(note="a dialog: Cancel · Confirm"), k="reset"),
    tn("The keys · the extremes · the looks", kit.tch(note="35.8 · 35.9 · 35.11"), k="info"),
    board="35.18")

LATER_TREE_ = ttree(
    "Not drawn yet",
    tn("Line up with the rifle", kit.tch(note="the unit's heading: the next ADR"), k="later"),
    tn("North from a GNSS module", kit.tch(note="once one is fitted"), k="later"),
    tn("On a tripod", kit.tch(note="its own reading distance"), k="later"))

TREE_LEGEND_ = ('<div class="legend">'
                '<span><b>A line</b>: a tap opens it</span>'
                '<span><b style="color:#b34d00">Orange name</b>: a page</span>'
                '<span><b>a · b · c</b>: its actions in the row\'s order, <span style="color:#b34d00">the one ringed as it opens</span> in orange</span>'
                '<span><b>Dashed line</b>: shown only when it applies</span>'
                '<span><b style="color:#c62828">Red</b>: asks first</span>'
                '<span><b style="border:1.5px dashed #6e6e73;border-radius:6px;padding:0 6px">Dashed box</b>: a '
                'proposal, not approved</span>'
                '<span><b style="color:#9a9a96">Pale</b>: not drawn yet</span>'
                '<span><span style="font-size:12px;border:1px solid #c4c4c0;border-radius:6px;padding:0 5px">35.n'
                '</span>: the board that draws it</span></div>')

B0T_TITLE = "35.0 The menu tree"
def B0T():
    return (kit.TREE_CSS + title(B0T_TITLE, "In 35.18's frame: the first page's places, each page under the one "
                                               "that opens it, with its actions. A page is at most four steps from the "
                                               "first page; Aim and North, which set one thing and go back, a fifth.") +
            row(col(1264, TREE_LEGEND_), top=20) +
            row(col(760, FIRST_TREE), col(468, EVERY_PAGE_TREE, '<div style="height:28px"></div>', LATER_TREE_),
                top=24))


def frame_label(words):
    return (f'<div style="font:600 15px/20px Inter,sans-serif;color:#55555a;letter-spacing:.04em;margin-bottom:12px">'
            f'{words}</div>')


B18_TITLE = "35.18 The frames"
def B18():
    return (title(B18_TITLE, "Two parts: the top row (Back, the title, the status) and the content, everything "
                                "else; a page's actions in a row at the content's foot. No rail: the content has the "
                                "width. Sizes in px on the 1280 × 720 screen.") +
            row(col(1280, frame_label("A PAGE"), frame_screen()), top=28) +
            row(col(1280, frame_label("A PAGE WITH ITS ACTIONS"), frame_actions_screen()), top=48) +
            row(col(1280, frame_label("THE SAME IN DEEPSEEK'S SKIN: HER WORLD BEHIND THE TOP ROW"),
                    in_skin("deepseek", frame_actions_screen)), top=48) +
            row(places_rows(FRAME_PLACES), top=20) +
            row(col(1280, frame_label("THE FIRST PAGE: PLACES TO GO, NO BACK AND NO TITLE"), first_page_screen()), top=48) +
            row(col(1280, frame_label("THE SAME IN DEEPSEEK'S SKIN"), in_skin("deepseek", first_page_screen)), top=48) +
            row(places_rows(FIRST_PLACES), top=20) +
            row(col(1280, frame_label("A QUESTION: THE CONTENT IS THE QUESTION, ITS ANSWERS THE ACTIONS"),
                    question_screen()), top=48) + row(question_table(), top=20) +
            row(col(1280, frame_label("AN ACTION THAT CAN'T BE UNDONE: A DIALOG OVER THE PAGE"), dialog_screen()),
                top=48) + row(places_rows(DIALOG_PLACES), top=20) +
            row(col(1280, frame_label("A FIELD REACHED BY THE KEYS: TYPED IN PLACE"), in_place_screen()), top=48) +
            row(places_rows(TYPING_PLACES), top=20) +
            row(col(1280, frame_label("AN INPUT BOX: ONE, ON EVERY PAGE. IT IS OPEN WHERE THE TYPING GOES, AND NOWHERE ELSE"),
                    input_states()), top=48) +
            row(col(1280, frame_label("A NUMBER TOUCHED, OR NO KEYBOARD: A NUMPAD OVER THE PAGE"), numpad_screen()), top=48) +
            row(places_rows(PAD_PLACES), top=20) +
            row(col(1280, frame_label("WORDS TOUCHED, OR NO KEYBOARD: A KEYBOARD OVER THE PAGE"), keyboard_screen()), top=48) +
            row(places_rows(KB_PLACES), top=20) +
            row(col(1280, frame_label("A DROP-DOWN LIST: OPEN OVER THE PAGE, UNDER ITS FIELD"), dropdown_screen()),
                top=48) +
            row(col(1280, frame_label("A DROP-DOWN IN THE BOTTOM RIGHT CORNER: THE LIST OPENS ABOVE IT"),
                    dropdown_screen(DD_CORNER_X, DD_CORNER_Y)), top=48) + row(places_rows(DD_PLACES), top=20) +
            row(col(1280, frame_label("A CHOICE OF A SET, A STEPPER: IN PLACE"), inputs_screen()), top=48) +
            row(places_rows(OTHER_PLACES), top=20) +
            row(col(1280, frame_label("A LIST: ITS ROWS SCROLL, THE OPEN ROW'S DETAIL BESIDE IT"), list_screen()),
                top=48) + row(places_rows(LIST_PLACES), top=20) +
            row(col(1280, frame_label("A TABLE: ITS ROWS SCROLL UNDER ITS HEADER"), table_screen()), top=48) +
            row(places_rows(TABLE_PLACES), top=20))


B20_TITLE = "35.20 Her band as the stage stands"


def _rail_mood(mood, make):
    """A screen drawn with her band in one of its moods (the girls' skins; Standard's top row has none)."""
    kit.RAIL_MOOD = mood
    try:
        return make()
    finally:
        kit.RAIL_MOOD = ""


def B20():
    cant = box(CONTENT_X, BODY_Y, CONTENT_W, 2 * LABEL_H,
               stacked([(tag("Can't be planned", CAP), CAP, "#fff"),
                        ("Its order names T6, which the stage doesn't have", BODY, "#fff")], pad=0, gap=8))
    cells = [("Ready: what every page shows", stage_framed("send")),
             ("The stage on the rifle: a thumbs-up", _rail_mood("sent", lambda: stage_framed("on"))),
             ("Something wrong (a stage that can't be planned, the rifle's link down): she worries with you",
              _rail_mood("worried", lambda: stage_framed("change", [], "Stage 9 • Prone", extra=cant, table=False)))]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:16px 40px;width:1280px">'
            f'{"".join(kit._half(t, scr) for t, scr in cells)}</div>')
    return (title(B20_TITLE, "In the girls' skins her band follows the stage: the same picture, only her face and "
                                "a hand change. Standard's top row stays plain.") + row(grid, top=28))


# ---- 35.22 an agent at work: a corrected match file against a change made at the match, and who is connected ----------

DECIDE_CHIP_W = (CONTENT_W - 4 * 16) // 5


def order_row(y, words, sub, shots):
    """One version of the stage's shot order: whose it is, then its shots, each that differs from the order as first
    printed with what it was, as on 35.7."""
    chips = "".join(kit.change_chip(CONTENT_X + i * (DECIDE_CHIP_W + 16), y + LABEL_H + 8, DECIDE_CHIP_W, 96,
                                    pos, tid, 2, was) for i, (pos, tid, was) in enumerate(shots))
    return label(CONTENT_X, y, CONTENT_W, words, sub=sub) + chips


def decide_framed():
    """The stage changed at the match, and its match file corrected since: both orders, one kept."""
    mine = [("Position 1", "T1", None), ("Position 2", "T2", None), ("Position 3", "T3", None),
            ("Position 4", "T4", None), ("Position 5", "T4", "T5")]
    new = [("Position 1", "T1", None), ("Position 2", "T2", None), ("Position 3", "T4", "T3"),
           ("Position 4", "T3", "T4"), ("Position 5", "T5", None)]
    body = (order_row(BODY_Y, "Your change", "10:40 • T5 pulled, its two rounds on T4", mine) +
            order_row(BODY_Y + LABEL_H + 8 + 96 + 24, "The new match file", "11:05 • put on by Claude", new))
    acts = [("Use the new file", "drop my change", False), ("Keep my change", "", True)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Stage 4 • Port holes") + body)


def decide_match_framed():
    stages = [st if st[0] != 4 else (4, "Port holes", [113] * 5, "?Keep change?", "") for st in kit.STAGES]
    return match_framed(stages)


def agent_status(name):
    """An agent at work, in the status's free place: Wi-Fi's arcs and its name."""
    return match_framed(status=status_lines3(extra=(("Wi-Fi", "live"),)).replace(">Wi-Fi<", f">{name}<"))


B22_TITLE = "35.22 An agent at work: its name, and a corrected match file"
def B22():
    return (title(B22_TITLE, "What the station shows when an agent puts a corrected match file on it after the "
                                "stage was changed at the match, and while an agent is connected.") +
            row(col(1280, frame_label("A STAGE BOTH CHANGED: ITS CARD SAYS SO"), decide_match_framed()), top=28) +
            row(col(1280, frame_label("OPENED: BOTH ORDERS, WITH WHAT EACH CHANGED; UNTIL ONE IS PICKED, YOUR CHANGE IS USED"),
                    decide_framed()), top=48) +
            row(col(1280, frame_label("AN AGENT AT WORK: ITS NAME IN THE STATUS, UNTIL 10 S AFTER ITS LAST REQUEST"),
                    agent_status("Claude")), top=48))


# ---- 35.23 starting up, and an application loading: what the screen shows before the first page -----------------------

BOOT_ART_H = 448                         # her world in the girls' skins, from the top: her band is its top 128 px
BOOT_ART_FADE = 144                      # its foot fades into the page, as her band's does
BOOT_BAR_W, BOOT_BAR_H = 560, 16
BOOT_TRACK = "#c4c4c0"                   # the ring's and the bar's track: darker than a button, to show on the page
_BOOT_ART = {}


def boot_art():
    """Her world whole (make_girls.py --boot): the picture her band is cut from, with its lower part."""
    import base64
    import io
    from PIL import Image
    if kit.SKIN not in _BOOT_ART:
        img = Image.open(kit.EDITIONS / "art" / f"{kit.SKIN}_boot.jpg").convert("RGB")
        img = img.resize((kit.W, kit.W * img.height // img.width), Image.LANCZOS).crop((0, 0, kit.W, BOOT_ART_H))
        buf = io.BytesIO()
        img.save(buf, "JPEG", quality=86)
        _BOOT_ART[kit.SKIN] = "data:image/jpeg;base64," + base64.b64encode(buf.getvalue()).decode()
    return _BOOT_ART[kit.SKIN]


def boot_ring(cx, cy, r=36, width=10):
    """The unit's ring (32.1), at the station's size: it turns while how long is not known."""
    side = 2 * (r + width)
    c = 2 * 3.14159 * r
    return box(cx - side // 2, cy - side // 2, side, side,
               f'<svg width="{side}" height="{side}" viewBox="{-side / 2} {-side / 2} {side} {side}" '
               f'style="display:block" aria-hidden="true">'
               f'<circle r="{r}" fill="none" stroke="{BOOT_TRACK}" stroke-width="{width}"></circle>'
               f'<circle r="{r}" fill="none" stroke="{ORANGE}" stroke-width="{width}" stroke-linecap="round" '
               f'stroke-dasharray="{c / 4:.1f} {c:.1f}" transform="rotate(-30)"></circle></svg>')


def boot_bar(y, percent):
    """How far, while it is known: the bar and its percent, in the middle of the screen."""
    x = (kit.W - BOOT_BAR_W) // 2
    return (box(x, y, BOOT_BAR_W, BOOT_BAR_H, "", f"background:{BOOT_TRACK};border-radius:{BOOT_BAR_H // 2}px") +
            box(x, y, BOOT_BAR_W * percent // 100, BOOT_BAR_H, "",
                f"background:{ORANGE};border-radius:{BOOT_BAR_H // 2}px") +
            middle(y + 24, f"{percent}%", BODY))


def middle(y, words, size, colour="#fff"):
    return box(0, y, kit.W, round(size * 1.25), f'<div style="text-align:center;font-size:{size}px;'
               f'line-height:{round(size * 1.25)}px;color:{colour};white-space:nowrap">{words}</div>')


def boot_screen(caption, value="", percent=None, version="v1.6.0"):
    """The station's boot screen: the page's material, nothing of a page on it. In the middle of the screen; in a
    girl's skin, under her world."""
    hers = kit.SKIN != "standard"
    top = BOOT_ART_H if hers else 216                      # where the block starts
    art = (box(0, 0, kit.W, BOOT_ART_H, "", f"background:url({boot_art()}) 0 0/100% 100%;border-radius:6px 6px 0 0;"
               f"-webkit-mask:linear-gradient(#000 {BOOT_ART_H - BOOT_ART_FADE}px,transparent)") if hers else "")
    if percent is None:
        body = boot_ring(kit.W // 2, top + 56) + middle(top + 120, caption, BODY)
    else:
        top += 12 if hers else 0
        body = middle(top, caption, BODY, CAPTION) + middle(top + 44, value, 40) + boot_bar(top + 112, percent)
    return screen(art + body + middle(672, version, CAP, CAPTION))


def not_loaded_screen():
    """An application not loaded: nothing else is in the flash now, so the station stays here until one is."""
    top = BODY_Y if kit.SKIN == "standard" else BODY_Y + 16
    return screen(box(CONTENT_X + 16, CONTENT_Y, CONTENT_W, TITLE_H,
                      f'<div style="height:100%;display:flex;align-items:center;font-size:{BODY}px">'
                      f'{tag("M5Stack demo was not loaded")}</div>') +
                  box(CONTENT_X + 16, top, CONTENT_W - 32, 2 * LABEL_H,
                      stacked([("The card stopped answering at 45%", BODY, "#fff"),
                               ("Put the card back in, then try again, or pick another application", CAP, CAPTION)],
                              pad=0, gap=8)) +
                  rail_actions([("Applications", "", False), ("Try again", "", True)]))


START_WAITS = [
    ["Switched on", "About 4 s", "Dark until the screen can light, then the first page at once. The ring only while the pages "
     "are still being made: a very large match"],
    ["An application from the card", "16 to 20 s", "Its name, a bar and its percent; its version at the foot"],
    ["The first start after an update<br>with a new radio", "14 s", "The same bar; then the station starts again by itself"],
]

B23_TITLE = "35.23 Starting up, and loading an application"
def B23():
    return (title(B23_TITLE, "What the screen shows before the first page. A ring turns while the station can't say "
                                "how long; a bar fills when it can.") +
            row(col(1280, frame_label("STARTING: WHILE THE FIRST PAGE IS NOT READY WHEN THE SCREEN LIGHTS"),
                    boot_screen("Starting")), top=28) +
            (row(col(1280, frame_label("THE SAME IN CLAUDE'S SKIN: HER WORLD, WHOSE TOP IS THE BAND ON EVERY PAGE"),
                     in_skin("claude", lambda: boot_screen("Starting"))), top=48) +
             row(col(1280, frame_label("AND IN DEEPSEEK'S"), in_skin("deepseek", lambda: boot_screen("Starting"))),
                 top=48) if kit.SKIN == "standard" else "") +
            row(col(1280, frame_label("AN APPLICATION LOADING FROM THE CARD"),
                    boot_screen("Loading", "Planning station", 45)), top=48) +
            row(col(1280, frame_label("THE FIRST START AFTER AN UPDATE THAT BRINGS A NEW RADIO"),
                    boot_screen("Finishing the update", "The radio", 64)), top=48) +
            row(col(1280, frame_label("AN APPLICATION NOT LOADED: WHY, AND WHAT TO DO"), not_loaded_screen()), top=48) +
            row(col(1264, table(["The wait", "How long", "What it shows"],
                                [[f'<span style="color:#1c1c1e">{w}</span>', *rest] for w, *rest in START_WAITS],
                                widths=[400, 160, None])),
                top=32))


# ---- 35.24 applications: the loader's list, and the station's way to it ------------------------------------------------

APPS = [("Planning station", "v1.6.0 • in use", "tick"), ("M5Stack demo", "V1.0 • 5.2 MB", ""),
        ("Range logger", "0.3 • 15.1 MB", "big")]


ON_WIFI = "Wi-Fi: owmc-loader-1234567.local"


def loader_title(words, wifi=ON_WIFI):
    """The loader's top row: the page's name, and under it how it stands on Wi-Fi; it has nothing to go back to and no
    links to show."""
    return kit.page_title(CONTENT_X + 20, CONTENT_Y, words, wifi, w=LIST_ROW_W - 20)


def apps_framed(open_, detail, acts=(), apps=APPS, wifi=ON_WIFI):
    """The loader's page, in 35.18's frame: the applications a list, the open one beside it, what it can do at the foot."""
    rows = [(n, sub, TICK if kind == "tick" else "", n == open_, tag("can't load", CAP) if kind == "big" else "")
            for n, sub, kind in apps]
    return screen(rail_actions(acts) + loader_title("Applications", wifi) + list_rows_(rows) + detail)


def words_at(y, words, h=64):
    return say(DX + 20, y, DW - 40, h, words)


def app_in_use():
    return (value_box(DX, BODY_Y, DW, "In use", "Starts when the Tab5 is switched on") +
            value_box(DX, BODY_Y + 112, DW, "Version", "v1.6.0") +
            value_box(DX, BODY_Y + 224, DW, "Its file", "On the card"))


def app_other():
    return (value_box(DX, BODY_Y, DW, "Version", "V1.0") +
            value_box(DX, BODY_Y + 112, DW, "Its settings", "Kept from last time") +
            words_at(BODY_Y + 240, "It replaces Planning station, whose settings are kept on the card."
                                   "<br>To come back here: switch the Tab5 on with a finger on the screen.", 96))


def app_too_big():
    return (value_box(DX, BODY_Y, DW, "Can't be loaded", "It needs 15.1 MB; there is room for 14.4") +
            value_box(DX, BODY_Y + 112, DW, "Version", "0.3"))


def alone_framed(why, then, wifi=ON_WIFI):
    """Only the one in use, nothing else to pick: it still starts; under it, why there is no more."""
    under = (box(CONTENT_X + 16, BODY_Y + 128, LIST_ROW_W - 32, 232,
                 f'<div style="font-size:{BODY}px;line-height:40px">{why}</div>'
                 f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION};margin-top:8px">{then}</div>'))
    detail = (value_box(DX, BODY_Y, DW, "In use", "Starts when the Tab5 is switched on") +
              value_box(DX, BODY_Y + 112, DW, "Version", "v1.6.0"))
    return apps_framed("Planning station", detail + under, [("Look again", "", False), ("Start", "", True)], APPS[:1],
                       wifi)


def nothing_framed():
    """A copy cut short and its card gone: nothing in the flash starts, and there is nothing to pick."""
    body = box(CONTENT_X + 20, BODY_Y, CONTENT_W - 40, 2 * LABEL_H,
               stacked([(tag("Nothing to start"), BODY, "#fff"),
                        ("The last application was not loaded to its end. Put the card back in, then look again", CAP,
                         CAPTION)], pad=0, gap=12))
    return screen(rail_actions([("Look again", "", True)]) + loader_title("Applications", "No Wi-Fi: no network known yet") + body)


APPS_SETTINGS = [("Power", "82% • on battery"), ("Motion sensor", "the station's own"), ("This station", "v1.6.0"),
                 ("Applications", "3 on the card")]


def settings_apps():
    detail = (value_box(DX, BODY_Y, DW, "In use", "Planning station") +
              value_box(DX, BODY_Y + 112, DW, "On the card", "M5Stack demo, Planning station, Range logger"))
    return settings_framed("Applications", detail, [("Open the list", "", False)], rows=APPS_SETTINGS,
                           scrolled=(4 / 8, 4 / 8))


B24_TITLE = "35.24 Applications"
def B24():
    pairs = [("NOTHING ELSE ON THE CARD", alone_framed("No others on the card", "An application is a firmware file "
                                                                             "(.bin) in the card's folder apps.")),
             ("NO CARD", alone_framed("No card", "Put the card with the applications in, then look again.",
                                     "Wi-Fi: joining Range house ...")),
             ("NOTHING THAT STARTS, AND NO CARD", nothing_framed()),
             ("ONE THAT CAN'T BE LOADED SAYS WHY", apps_framed("Range logger", app_too_big())),
             ("LOADING, WHEN THE ONE IN USE IS NOT ON THE CARD: SAVED THERE FIRST",
              boot_screen("Saving to the card", "Planning station", 60)),
             ("THEN THE NEW ONE", boot_screen("Loading", "M5Stack demo", 15, "V1.0")),
             ("A FILE COMING IN, OVER WI-FI OR USB", boot_screen("Receiving", "Range logger", 40, ""))]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:28px 40px;width:1280px">'
            f'{"".join(kit._half(t, scr) for t, scr in pairs)}</div>')
    return (title(B24_TITLE, "The applications on the card: one tap opens one, a second loads it. The list opens from "
                                "the station's Settings, and when the Tab5 is switched on with a finger on the screen. An "
                                "agent or a browser does the same, and brings files, at the address under its title.") +
            row(col(1280, frame_label("THE LIST, AS IT OPENS: THE ONE IN USE"),
                    apps_framed("Planning station", app_in_use(), [("Start", "", True)])), top=28) +
            row(col(1280, frame_label("ANOTHER OPENED: WHAT LOADING IT MEANS, AND HOW TO COME BACK"),
                    apps_framed("M5Stack demo", app_other(), [("Load", "about 20 s", True)])), top=48) +
            row(col(1280, frame_label("FROM THE STATION: SETTINGS, APPLICATIONS"), settings_apps()), top=48) +
            row(grid, top=48))


# ---- 35.25 Wi-Fi, as phones have it (the owner, 2026-12-22): a switch, the networks heard, one page for each -----------

WIFI_GROUPS = [("Screen", "Standard • 80%"), ("Wi-Fi", "Range house"), ("Sound", "volume 50%"),
               ("Power", "82%"), ("Motion sensor", "from the station")]
HEARD = [("Range house", 3, True, "connected"), ("Workshop", 3, True, "joined before"),
         ("Neighbour 5", 2, True, ""), ("Clubhouse guest", 1, False, "")]
NET_W = DW - 24                          # a network's row, its list's scroll beside it
HW = (CONTENT_W - 16) // 2


switch, switch_row, strength = kit.switch, kit.switch_row, kit.strength


def network_row(i, name, n, lock, state, top):
    """A tap joins it, or asks for its password on its page; the i at the end of one joined before opens that page."""
    known = bool(state)
    y, w = top + i * 112, NET_W - (112 if known else 0)
    tick = f'<div style="width:44px">{TICK if state == "connected" else ""}</div>'
    row_ = card(DX, y, w, 96, f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;gap:4px;'
                              f'box-sizing:border-box">{tick}<div style="flex:1;min-width:0">'
                              f'{stacked([(name, BODY, "#fff")] + ([(state, CAP, CAPTION)] if state else []), pad=0)}</div>'
                              f'{strength(n, lock)}</div>')
    i_ = (f'<svg width="44" height="44" viewBox="0 0 24 24" style="display:block" aria-hidden="true"><circle cx="12" cy="12" '
          f'r="9.5" fill="none" stroke="{ORANGE}" stroke-width="2.2"></circle><path d="M12 11 L12 17" stroke="{ORANGE}" '
          f'stroke-width="2.6" stroke-linecap="round"></path><circle cx="12" cy="7.4" r="1.6" fill="{ORANGE}"></circle></svg>')
    if known:
        row_ += card(DX + w + 16, y, 96, 96, f'<div style="height:100%;display:flex;align-items:center;'
                                             f'justify-content:center">{i_}</div>')
    return row_


def wifi_framed(on=True, networks=HEARD, group="Range house", note="", connected=True):
    """Settings, Wi-Fi: the switch, then what the station hears; hidden ones and the phone's way at the foot."""
    rows = [(n, group if n == "Wi-Fi" else s) for n, s in WIFI_GROUPS]
    lst = list_rows_([(n, s, "", n == "Wi-Fi", "") for n, s in rows], scrolled=(0.0, 5 / 8))
    body = switch_row(DX, BODY_Y, DW, "Wi-Fi", on)
    if on:
        shown = "".join(network_row(i, *net, BODY_Y + 112) for i, net in enumerate(networks[:3]))
        body += shown + (scroll_bar(DX + DW - SCROLL_W, BODY_Y + 112, 336, 0.0, 3 / len(networks))
                         if len(networks) > 3 else "")
    if note:
        body += say(DX + 20, BODY_Y + 120, DW - 40, 64, note)
    acts = [("Set up with a phone", "", False), ("Add a network", "", False)] if on else []
    status = status_lines3(extra=(("Wi-Fi", "quiet"),)) if on and connected else status_lines3()
    return screen(rail_actions(acts) + status + title_of("Settings") + lst + body)


def password_box(typed="", typing=False, x=CONTENT_X, w=HW, y=BODY_Y):
    value = typed if typing else ("•" * len(typed) if typed else "")
    return kit.input_box(x, y, w, "Password", value, typing)


def network_parts(name, fields, acts=(), low=""):
    return rail_actions(acts) + status_lines3() + title_of(name) + fields + low


def network_page(*args, **kw):
    """One network's page, the same for a new one, one joined before, a hidden one and the first ever."""
    return screen(network_parts(*args, **kw))


def by_itself(on=True, x=CONTENT_X + HW + 16, y=BODY_Y):
    return switch_row(x, y, HW, "Join by itself", on, "whenever the station hears it")


def facts(*pairs, y=BODY_Y + 112):
    w = (CONTENT_W - 32) // 3
    return "".join(value_box(CONTENT_X + i * (w + 16), y, w, n, v) for i, (n, v) in enumerate(pairs))


def phone_page():
    side = 432
    steps = [("1", "On the phone, open the app ESP SoftAP Prov"), ("2", "Read this code with it"),
             ("3", "Pick the network there and type its password")]
    by_hand = "or join OWMC_STATION_1234567 there, code 48213907"
    words = "".join(f'<div style="display:flex;align-items:center;gap:20px;height:96px"><div style="flex:none;width:56px;'
                    f'height:56px;border-radius:28px;background:{kit.GREY};display:flex;align-items:center;'
                    f'justify-content:center;font-size:{BODY}px">{n}</div><div style="font-size:{BODY}px;line-height:40px">'
                    f'{w}' + (f'<div style="font-size:{CAP}px;line-height:28px;color:{CAPTION}">{by_hand}</div>' if n == "2"
                              else "") + '</div></div>' for n, w in steps)
    return screen(status_lines3() + title_of("Set up with a phone") +
                  card(CONTENT_X, BODY_Y, side + 32, side + 32, tap=False,
                       inner=f'<div style="padding:16px">{code_picture(side)}</div>') +
                  box(CONTENT_X + side + 80, BODY_Y, CONTENT_W - side - 96, 3 * 96, words) +
                  value_box(CONTENT_X + side + 60, BODY_Y + 336, CONTENT_W - side - 80, "The phone",
                            "Waiting for it" + kit.WORKING))


def code_picture(side):
    """A code for a phone's camera, as the station draws it: here only its look."""
    import random
    rnd, n = random.Random(9), 29
    corner = lambda r, c: max(abs(r - 3), abs(c - 3)) in (0, 1, 3)
    dark = []
    for r in range(n):
        for c in range(n):
            for r0, c0 in ((0, 0), (0, n - 7), (n - 7, 0)):
                if r0 - 1 <= r <= r0 + 7 and c0 - 1 <= c <= c0 + 7:
                    inside = r0 <= r < r0 + 7 and c0 <= c < c0 + 7
                    on = inside and corner(r - r0, c - c0)
                    break
            else:
                on = rnd.random() < 0.48
            if on:
                dark.append(f'<rect x="{c}" y="{r}" width="1.02" height="1.02"></rect>')
    return (f'<svg width="{side}" height="{side}" viewBox="-2 -2 {n + 4} {n + 4}" style="display:block;background:white" '
            f'fill="black" aria-hidden="true">{"".join(dark)}</svg>')


KEYS_LETTERS = [list("1234567890"), list("qwertyuiop"), list("asdfghjkl") + ["Del"], ["Aa"] + list("zxcvbnm") + [".", "-"],
                [("Cancel", 2), ("#+=", 1), ("Space", 5), ("Join", 2)]]
KEYS_SYMBOLS = [list("!@#$%^&*()"), list("-_=+[]{}\\|"), list(";:'\",.?/~") + ["Del"], list("`<>"),
                [("Cancel", 2), ("abc", 1), ("Space", 5), ("Join", 2)]]


def keyboard_over(page, what, typed, rows=None):
    """The station's keyboard over the page, as it is built, with the key that turns to the symbols."""
    import html
    out = [overlay(KB_X, KB_Y, KB_W, KB_H),
           box(KB_X + 16, KB_Y + 16, KB_W - 32, KB_HEAD,
               f'<div style="height:100%;display:flex;align-items:center;gap:20px;white-space:nowrap;padding:0 20px;'
               f'{kit.OPEN_LOOK}border-radius:22px;box-sizing:border-box">'
               f'<span style="font-size:{CAP}px;color:{ORANGE}">{what}</span>'
               f'<span style="font-size:{VALUE}px">{html.escape(typed)}{kit.CURSOR}</span></div>')]
    ky = KB_Y + 16 + KB_HEAD + 16
    for r, line in enumerate(rows or KEYS_LETTERS):
        x = KB_X + 16
        for k in line:
            k, span = k if isinstance(k, tuple) else (k, 1)
            w = span * KB_KEY_W + (span - 1) * KB_GAP
            main = k == "Join"
            out.append(card(x, ky + r * (KB_KEY_H + KB_GAP), w, KB_KEY_H,
                            centred(html.escape(k), BODY, kit.ON if main else "#fff"), kit.MAIN if main else kit.GREY))
            x += w + KB_GAP
    return screen(page + "".join(out))


B25_TITLE = "35.25 Wi-Fi"
def B25():
    new = password_box("Long-range", True) + by_itself() + facts(("Signal", "Strong"), ("Security", "WPA2"))
    halves = [
        ("ITS SYMBOLS, AFTER #+=", keyboard_over(network_parts("Neighbour 5", new), "Password", "Long-range_22",
                                                 KEYS_SYMBOLS)),
        ("NOT LET IN: THE PASSWORD STAYS, TO BE PUT RIGHT",
         network_page("Neighbour 5", password_box("Long-range_22", True) + by_itself() +
                      facts(("Signal", "Fair"), ("Security", "WPA2")), [("Join", "", True)],
                      box(CONTENT_X + 20, BODY_Y + 240, CONTENT_W - 40, 48, tag("Not let in: check the password")))),
        ("ADD A NETWORK: THE SAME PAGE, ITS NAME TYPED TOO",
         network_page("Add a network", kit.input_box(CONTENT_X, BODY_Y, HW, "Name", "Range-hidden", True) +
                      password_box(x=CONTENT_X + HW + 16) + by_itself(x=CONTENT_X, y=BODY_Y + 112),
                      [("Join", "", True)],
                      say(CONTENT_X + 20, BODY_Y + 224, CONTENT_W - 40, 72,
                          "For a hidden network. The Tab5 hears 2.4 GHz only: a network or a phone's hotspot on 5 GHz "
                          "can't be joined."))),
        ("ONE JOINED BEFORE, BY ITS i: THE SAME PAGE",
         network_page("Range house", password_box("0123456789") + by_itself() +
                      facts(("Signal", "Strong"), ("Security", "WPA2"), ("Address", "10.0.0.24")),
                      [("Forget", "", False)])),
        ("THE FIRST TIME: NOTHING JOINED YET",
         wifi_framed(networks=[(n, k, lock, "") for n, k, lock, _ in HEARD], group="not connected", connected=False)),
        ("OFF: NOTHING BUT THE SWITCH",
         wifi_framed(False, group="off")),
        ("THE FIRMWARE'S UPDATE MOVES TO THIS STATION",
         settings_framed("This station", value_box(DX, BODY_Y, DW, "Date and time • from Wi-Fi", "22 Dec 18:40") +
                         kit.field_row(DX, BODY_Y + 112, DW, 96, "Firmware", "v1.6.0",
                                       sub="up to date • tap to check again") +
                         value_box(DX, BODY_Y + 224, DW, "Its name on the network", "owmc-station-1234567.local"),
                         rows=[("Sound", "volume 50%"), ("Power", "82%"), ("Motion sensor", "from the station"),
                               ("This station", "v1.6.0 • up to date"), ("Applications", "one in use")],
                         scrolled=(3 / 8, 5 / 8))),
    ]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:28px 40px;width:1280px">'
            f'{"".join(kit._half(t, scr) for t, scr in halves)}</div>')
    return (title(B25_TITLE, "As phones have it: a switch, then the networks the station hears; a tap joins one. One "
                             "page holds a network's password and settings, whichever way it is come to.") +
            row(col(1280, frame_label("SETTINGS, WI-FI: THE ONE IN USE FIRST, THEN THE STRONGEST"), wifi_framed()), top=28) +
            row(col(1280, frame_label("A NEW ONE TAPPED: ITS PAGE, READY FOR ITS PASSWORD"),
                    network_page("Neighbour 5", password_box("", True) + by_itself() +
                                 facts(("Signal", "Fair"), ("Security", "WPA2")), [("Join", "", True)])), top=48) +
            row(col(1280, frame_label("WITHOUT THE STATION'S KEYBOARD, THE SCREEN'S COMES UP BY ITSELF"),
                    keyboard_over(network_parts("Neighbour 5", new), "Password", "Long-range")), top=48) +
            row(col(1280, frame_label("SET UP WITH A PHONE: A PAGE OF ITS OWN"), phone_page()), top=48) +
            row(grid, top=48))


# ---- 35.26, what the check of the unit's settings found missing (settings.md) ------------------------------------------

BUILT_GROUPS = [("Screen", "Standard • 80%"), ("Wi-Fi", "Range house"), ("Links", "rifle, Kestrel"), ("Sound", "volume 50%"),
                ("Power", "82%"), ("Motion sensor", "from the station"), ("This station", "v1.6.0 • up to date"),
                ("Applications", "one in use")]


def groups(open_, first=0, **subs):
    """Settings with one of its groups open: the five rows in view from `first`."""
    rows = [(n, subs.get(n.replace(" ", "_"), s)) for n, s in BUILT_GROUPS]
    return dict(open_=open_, rows=rows[first:first + 5],
                scrolled=(first / len(rows), 5 / len(rows)))


def stepped(i, words, value, sv=208):
    lw = DW - (2 * STEP_KEY + sv + 32)
    y = BODY_Y + i * 112
    return caption_at(DX, y, lw, words) + stepper(DX + lw, y, value, sv)


def battery_empty():
    behind = (f'<div style="position:absolute;inset:0;filter:blur(6px)">{frame_parts()}</div>'
              f'<div style="position:absolute;inset:0;background:rgba(0,0,0,0.18)"></div>')
    x, y, w = DIALOG_X + 32, DIALOG_Y + 24, DIALOG_W - 64
    return screen(behind + box(DIALOG_X, DIALOG_Y, DIALOG_W, DIALOG_H, "", kit.glass()) +
                  box(x, y, w, 56, "Battery empty", f"font-size:{VALUE}px;line-height:56px") +
                  box(x, y + 72, w, 144, "The station switches off in 48 s, its files kept. Plug it in to go on.",
                      f"font-size:{BODY}px;line-height:42px") +
                  card(DIALOG_X + 16, DIALOG_Y + DIALOG_H - 112, DIALOG_W - 32, 96, centred("Switch off now", BODY)))


def clock_page():
    w = (CONTENT_W - 64) // 5
    boxes = "".join(kit.input_box(CONTENT_X + i * (w + 16), BODY_Y, w, n, v, i == 3)
                    for i, (n, v) in enumerate([("Day", "22"), ("Month", "12"), ("Year", "2026"), ("Hour", "18"),
                                                ("Minute", "40")]))
    return screen(rail_actions([("Set", "", True)]) + status_lines3() + title_of("Date and time") + boxes)


B26_TITLE = "35.26 Settings the unit has and the station did not"
def B26():
    screen_ = (kit.field_row(DX, BODY_Y, DW, 96, "Skin", "Standard") + stepped(1, "Brightness", "80%") +
               stepped(2, "Sleep after", "5 min") +
               switch_row(DX, BODY_Y + 336, DW, "Upside down", False))
    power = (value_box(DX, BODY_Y, DW, "Battery", "82%") + stepped(1, "Charge at", "1 A") +
             switch_row(DX, BODY_Y + 224, DW, "USB-A power", False) + stepped(3, "Switch off after", "2 h"))
    station = (kit.field_row(DX, BODY_Y, DW, 96, "Date and time", "22 Dec 18:40", sub="from Wi-Fi") +
               kit.field_row(DX, BODY_Y + 112, DW, 96, "Firmware", "v1.6.0", sub="v1.7.0 did not start") +
               value_box(DX, BODY_Y + 224, DW - 248, "Its name on the network", "owmc-station-1234567.local") +
               value_box(DX + DW - 232, BODY_Y + 224, 232, "The card", "12.4 GB free") +
               switch_row(DX, BODY_Y + 336, DW, "Agents on the network", False, "may read and change matches at that name"))
    return (title(B26_TITLE, "From the check of every setting on the rifle's unit. Each is a row on a page the "
                                "station already has.") +
            row(col(1280, frame_label("POWER: OFF BY ITSELF WHEN UNTOUCHED FOR 1, 2 OR 5 HOURS, OR NEVER. NEVER WHILE CHARGING"),
                    settings_framed(detail=power, acts=[("Switch off", "", False)], **groups("Power", 1))), top=28) +
            row(col(1280, frame_label("ON A BATTERY AT 5%, OVER ANY PAGE. PLUGGED IN, IT GOES AWAY BY ITSELF"),
                    battery_empty()), top=48) +
            row(col(1280, frame_label("THIS STATION: AGENTS LET IN ONLY WHEN SWITCHED ON; AN UPDATE THAT DID NOT START, SAID"),
                    settings_framed(detail=station, **groups("This station", 3))), top=48) +
            row(col(1280, frame_label("ITS DATE AND TIME TOUCHED, FOR A RANGE WITH NO WI-FI"), clock_page()), top=48) +
            row(col(1280, frame_label("SCREEN: UPSIDE DOWN, SO THE CABLE CAN COME FROM EITHER SIDE"),
                    settings_framed(detail=screen_, **groups("Screen"))), top=48))


# ---- 35.27, linking a rifle, and what the link puts on the unit's screens (link.md) -------------------------------------
# The unit's own screens are the manual's drawings (docs/user_manual/tools/screens.py), at the unit's size.

UNIT_N, STATION_N = "HUD-1234567", "Station-7654321"


def unit_snap(html_, words):
    w = 456 if 'class="scr L"' in html_ else 280
    if kit.SKIN != "standard":              # marked, so an edition dresses it as the unit wears her (girl_boards.py)
        html_ = f"<!--unit-->{html_}<!--/unit-->"
    return (f'<div class="unit" style="width:{w}px">{html_}<div style="font:500 15px/21px Inter,sans-serif;color:#2a2a2e;'
            f'margin-top:14px">{words}</div></div>')


def unit_row(*snaps):
    return f'<style>.sb .unit .scr{{font-family:Montserrat,sans-serif;font-weight:400}}</style><div style="display:flex;gap:40px;align-items:flex-start;width:1280px">{"".join(snaps)}</div>'


def rifle_page(title_, body, acts=(), link="quiet"):
    return screen(rail_actions(acts) + status_lines3(link) + title_of(title_) + body)


def rifles_in_reach(state=""):
    """Those with their Station page open, the nearest first; the one touched waits for its answer."""
    body = say(CONTENT_X + 20, BODY_Y, CONTENT_W - 40, 80, "On the rifle, open Settings, Station, and keep it open.")
    end = {"": "", "asked": f'<div style="font-size:{CAP}px">Answer on the rifle{kit.WORKING}</div>',
           "refused": tag("Not now, said the rifle")}[state]
    body += card(CONTENT_X, BODY_Y + 96, CONTENT_W, 96,
                 f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;padding:0 24px;'
                 f'font-size:{BODY}px">{UNIT_N}{end}</div>', CURRENT if state == "asked" else kit.GREY)
    if not state:
        body += say(CONTENT_X + 20, BODY_Y + 208, CONTENT_W - 40, 64, f"Looking for others{kit.WORKING}")
    return rifle_page("Link a rifle", body, link="off")


def links_groups(rifle, kestrel="Kestrel 5700"):
    return (kit.field_row(DX, BODY_Y, DW, 96, "Rifle", rifle[0], sub=rifle[1]) +
            kit.field_row(DX, BODY_Y + 112, DW, 96, "Kestrel", kestrel, sub="connected"))


def rifle_linked():
    w = (CONTENT_W - 16) // 2
    cells = [("The link", "Connected"), ("Its card", "12 rows • A, B, C"), ("On its card", "Stage 4 • Port holes"),
             ("Taken at", "18:42")]
    return rifle_page(UNIT_N, "".join(value_box(CONTENT_X + i % 2 * (w + 16), BODY_Y + i // 2 * 112, w, n, v)
                                      for i, (n, v) in enumerate(cells)), [("Forget", "", False)])


B27_TITLE = "35.27 A station and a rifle, linked"
def B27():
    import screens as unit
    hub = [dict(label="Kestrel", value="Off", icon="bluetooth"), dict(label="Station", value="Not linked", icon="list"),
           dict(label="Calibrate", value="Compass not done", icon="compass")]
    halves = [("A TAP ON IT ASKS THE RIFLE", rifles_in_reach("asked")),
              ("NOT NOW: ANOTHER TAP ASKS AGAIN", rifles_in_reach("refused")),
              ("LINKED: SETTINGS, LINKS", settings_framed(detail=links_groups((UNIT_N, "connected")), **groups("Links"))),
              ("ITS PAGE: WHAT THE RIFLE SAYS OF ITSELF", rifle_linked())]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:28px 40px;width:1280px">'
            f'{"".join(kit._half(t, scr) for t, scr in halves)}</div>')
    return (title(B27_TITLE, "Linked once, with a yes on the rifle; from then on they connect by themselves whenever "
                                "both are awake. A stage waits until Pull on the rifle.") +
            row(col(1280, frame_label("ON THE STATION: SETTINGS, LINKS, RIFLE. THE RIFLES THAT ARE READY"),
                    rifles_in_reach()), top=28) +
            row(col(1280, frame_label("ON THE RIFLE'S UNIT: LINKING"), unit_row(
                unit_snap(unit.page_p("Settings", hub, back=False, scroll=0.3),
                          "<b>A new row, Station.</b> Always there: it is the way in the first time."),
                unit_snap(unit.station_page(False), "<b>Its page, nothing linked.</b> The unit can be found only while this is open."),
                unit_snap(unit.station_asks(),
                          "<b>The question.</b> Link or Not now; no answer in 30 s is Not now."),
                unit_snap(unit.station_page(True), "<b>Its page once linked.</b> Connected, or Not in reach. Forget asks first."))), top=48) +
            row(grid, top=48) +
            row(col(1280, frame_label("ON THE UNIT: PULL. THE LINE OVER IT SAYS WHAT IT WOULD TAKE"), unit_row(
                unit_snap(unit.dope_station("Stage 4, Port holes", "2 targets, 2:00", True),
                          "<b>A stage waits.</b> Pull puts it on the card at once: it is already here, even if the station "
                          "is out of reach by now."),
                unit_snap(unit.dope_station("Stage 4, Port holes", "from the station", None),
                          "<b>Taken.</b> The station says On the rifle, and when."),
                unit_snap(unit.dope_station("Stage 4, sent again", "2 targets, 2:00", True),
                          "<b>Sent again,</b> with new holds: the card keeps the old ones until Pull."),
                unit_snap(unit.dope_station("Nothing sent yet", "Station connected", False),
                          "<b>Nothing to take.</b> The second line is Station not in reach when it is not."))), top=48) +
            row(unit_row(
                unit_snap(unit.dope_station("Stage 4, Port holes", "2 targets, 2:00", True, "L"), "<b>On its side.</b>"),
                f'<div style="width:700px;font:400 16px/24px Inter,sans-serif;color:#2a2a2e"><b>With a Kestrel on as well:</b> '
                f'one Pull, and the line says from where. A stage sent from the station and not taken yet comes first. Once '
                f'it is taken the line says "Stage 4 is on the card", and under it "Pull takes the Kestrel\'s": Pull is the '
                f'Kestrel\'s again, as today.<br><br><b>With no station linked</b> the tile is as it is today.<br><br>'
                f'<b>On the station</b> a stage\'s last action is <b>Link a rifle</b>, then Send, until one is linked.</div>'),
                top=36) +
            row(col(1280, frame_label("ON THE UNIT: THE STAGE'S TIME ON THE TIMER"), unit_row(
                unit_snap(unit.timer_stage(), "<b>After Pull</b> the stage's time is the first of the timer's times. The shooter's "
                                        "own three stay as they are."),
                unit_snap(unit.timer_stage(True), "<b>Tapped, it is armed,</b> as any other. Pull never arms the timer: a shot "
                                            "at the zero range would start it."),
                unit_snap(unit.timer_stage(kind="L"), "<b>On its side,</b> two by two. The stage's time goes when its stage leaves "
                                                "the card. A stage with no one time adds nothing."))), top=48))


# ---- 35.28 the status corner, 35.29 the resolver ---------------------------------------------------------------------------

SHEET_W, SHEET_H = 640, 16 + 4 * 112


def corner_sheet(rows):
    """What the corner opens: three switches, then Close, Restart and Switch off."""
    w = SHEET_W - 32
    bw = (w - 32) // 3
    inner = "".join(kit.switch_row(16, 16 + i * 112, w, name, on, sub) for i, (name, on, sub) in enumerate(rows))
    for i, words in enumerate(("Close", "Restart", "Switch off")):
        red = i == 2
        inner += card(16 + i * (bw + 16), 16 + 3 * 112, bw, 96, centred(words, BODY, kit.ON if red else "#fff"), kit.DANGER if red else kit.GREY)
    return box((1280 - SHEET_W) // 2, (720 - SHEET_H) // 2, SHEET_W, SHEET_H, inner, kit.glass())


CORNER_ON = [("Wi-Fi", True, "Range house"), ("Bluetooth", True, "the rifle and the Kestrel"), ("Kestrel", True, "Kestrel 5700")]
CORNER_OFF = [("Wi-Fi", True, "Range house"), ("Bluetooth", False, "the rifle and the Kestrel"),
              ("Kestrel", False, "Bluetooth is off")]

B28_TITLE = "35.28 The status corner"
def B28():
    return (built(B28_TITLE, "The corner with the battery and the links is a button on every page. The Tab5's own power "
                             "button goes to its power chip alone, so what the unit's opens, Restart and Switch off, is here, "
                             "with the radios' switches.") +
            row(col(1280, frame_label("OPENED FROM THE FIRST PAGE"), screen(corner_page(CORNER_ON))), top=28) +
            row(col(1280, frame_label("BLUETOOTH OFF: BOTH LET GO, AND KEPT SO OVER A RESTART"), screen(corner_page(CORNER_OFF))),
                top=48) +
            row(col(1280, frame_label("SWITCH OFF ASKS; RESTART ACTS AT ONCE"), screen(corner_page(CORNER_ON, ask_off()))), top=48))


def corner_page(rows, over=None):
    page_ = first_page(off=not rows[1][1])
    inner = page_[page_.index(">") + 1:page_.rindex("</div>")]
    return (inner + '<div style="position:absolute;inset:0;background:rgba(0,0,0,.45)"></div>' + (over or corner_sheet(rows)))


def ask_off():
    """What can't be undone at a tap asks first, as everywhere (35.18's dialog)."""
    return ask("Switch off?", "Switch off")


BIG = 140                               # the answer's digits: plex_140, the running clock's (35.15)
RES_W = 376                             # the resolver's columns: two of steppers, then the wind's ring
RING_X, RING_W = CONTENT_X + 2 * (RES_W + 16), CONTENT_W - 2 * (RES_W + 16)
RES_Y = BODY_Y + 176 + 16               # under the answer
RES_RANGE = 150                         # what is asked, m


def big_hold(x, w, name, value, mark=""):
    return (box(x, BODY_Y, w, 40, f'<div style="height:100%;display:flex;align-items:center;gap:12px;font-size:{CAP}px;'
                                  f'color:{CAPTION}">{name}{mark}</div>') +
            box(x, BODY_Y + 32, w, 144, f'<div style="font-size:{BIG}px;line-height:148px;margin-top:-4px;white-space:nowrap">{value}</div>'))


def step_pair(x, y, name, value, w=RES_W, typing=False):
    """The one input box between minus and plus: stepped, held too, or typed into."""
    vw = w - 2 * STEP_KEY - 32
    return (card(x, y, STEP_KEY, 96, centred("−", 40)) + kit.input_box(x + STEP_KEY + 16, y, vw, name, value, typing) +
            card(x + STEP_KEY + 16 + vw + 16, y, STEP_KEY, 96, centred("+", 40)))


def elevation(r):
    return kit.up_words(kit.elev(r))


def clock_words(hour):
    return f"{int(hour) or 12}:{'30' if hour % 1 else '00'}"


def holds_at(r, speed, hour):
    """The drawn rifle's wind hold in words, for a wind from an hour of the clock."""
    across = math.sin(math.radians(hour * 30))
    return f"{'R' if across >= 0 else 'L'}{kit.wind_hold(r, speed * abs(across)):.1f}"


def resolver_framed(what_if=False):
    """One target: the answer across the top, what it stands on under it, each changed in its place."""
    r = RES_RANGE
    speed, gust, hour = (4.0, 6.0, 4.5) if what_if else (kit.WIND[0], kit.WIND[1], 3)
    x2, half = CONTENT_X + RES_W + 16, (RES_W - 16) // 2
    y1, y2, y3 = RES_Y, RES_Y + 112, RES_Y + 224
    answer = (big_hold(CONTENT_X, RES_W, "Elevation, mil", elevation(r)) +
              big_hold(x2, RES_W, "Wind, mil", holds_at(r, speed, hour), tag("What if", CAP, pad=8) if what_if else "") +
              big_hold(RING_X, RING_W, "Gust, mil", holds_at(r, gust, hour)))
    small = lambda x, name, v: card(x, y1, RES_W, 96, stacked([(name, CAP, CAPTION), (v, VALUE, "#fff")]))
    asked = (step_pair(CONTENT_X, y1, "Range, m", f"{r}", typing=True) + small(x2, "Angle", "level") +
             step_pair(CONTENT_X, y2, "Wind, m/s", f"{speed:.1f}") + step_pair(x2, y2, "Gust, m/s", f"{gust:.1f}"))
    which = (choice(CONTENT_X, y3, half, 96, "Now", picked=not what_if) +
             choice(CONTENT_X + half + 16, y3, half, 96, "What if", picked=what_if) +
             box(x2, y3, RES_W, 96, stacked([("Wind in use", CAP, CAPTION),
                                             (f"{kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s from 3:00" if what_if else "20 s ago",
                                              CAP, "#fff")], pad=16)))
    ring = (kit.panel(RING_X, y1, RING_W, BODY_Y + BODY_H - y1, lambda w, h: kit.wind_ring(w, h, hour, "Aim")) +
            box(RING_X + 20, y1 + 8, 110, 76, stacked([("From", CAP, CAPTION), (clock_words(hour), VALUE, "#fff")], pad=0)))
    return screen(status_lines3() + title_of("Resolver • TAC22-16") + answer + asked + which + ring)


B29_TITLE = "35.29 The resolver: one target"


def side(name, words, w=296):
    """A reason beside a drawing."""
    return col(w, note(f"<b>{name}.</b> {words}"))


def B29():
    return (built(B29_TITLE, "What do I hold now, and what if. One target, its answer as large as a running clock's digits, "
                                "and all it stands on changed under it. Several targets, and whatever goes to the rifle, are "
                                "in Targets (35.30).") +
            row(col(1280, frame_label("NOW: THE WIND IN USE, THE ANSWER MOVES WITH IT"), resolver_framed()), top=28) +
            row(col(1280, frame_label("WHAT IF: ANY CHANGE TO THE WIND STARTS IT; NOW PUTS THE WIND IN USE BACK"), resolver_framed(True)),
                top=48) +
            row(side("One target", "Several are a list or a match in Targets. The room goes to the gust's hold at full size and "
                     "to the wind's ring. Angle takes the station's own tilt, held upright with its back to the target."),
                side("No Send", "The rifle holds one stage at a time, so a question sent in the middle of a match would replace "
                     "the stage about to be shot. What is on the rifle is always a stage or a list from Targets."),
                side("The ring", "Touch the side the wind blows from, or drag. The disc marks it, joined to the arrow that comes in "
                     "to the shooter; between two hours it says the half. The target is at 12."), top=40) +
            row(side("U and D", "U is up, D is down, nearer than the zero: a letter first, as R and L are for the wind."),
                side("Now, or what if", "A changed wind is a question: tagged by the answer, taken by no other page, and gone "
                     "when the page is left. Now is the wind in use on Weather, the Kestrel's or by hand."),
                top=28) +
            row(side("From a target", "Its Holds, on a stage's ranges (35.3) or a list (35.30), opens this page with its range and "
                     "angle filled in. Nothing changed here changes the target."),
                side("By keys", "Digits go into the box that is open, the range first; − and + step it; ↑ ↓ and Tab open the next; "
                     "← → turn the wind by half an hour; N is Now or What if, A the angle. Esc puts back what is typed, then goes back."),
                side("Left out, on purpose", "Hit probability: it needs the shooter's own spread, which nobody has measured. A "
                     "moving target, a reticle. Truing stays under Rifles (35.16)."), top=28))


# ---- 35.30 Targets: the matches and the lists made by hand ----------------------------------------------------------------

SETS = [("Rimfire PRS, round two", "match • 10 stages"), ("Club range", "by hand • 3 targets"),
        ("Centre-fire match", "match • 15 stages"), ("23 Dec", "by hand • 2 targets")]
CLUB = [("T1", 100, 150), ("T2", 150, 100), ("T3", 175, 100)]     # name, range m, plate mm


def list_holds(r):
    return f"{elevation(r)}&nbsp;&nbsp;{holds_at(r, kit.WIND[0], 3)}"


def sets_framed(open_=0, more=()):
    """Targets: every match and list on the card, the open one's contents beside it; more: actions before Open."""
    rows = list_rows([(n, sub, i == 0, i == open_) for i, (n, sub) in enumerate(SETS)])
    name, sub = SETS[open_]
    detail = label(DX, BODY_Y, DW, name, sub="10 stages • 37 targets" if open_ == 0 else "3 targets • by hand")
    if open_ == 0:
        checks = [(False, "Ranges for 33 of 37 targets", "stage 9 gives none"), (True, "Every course of fire", "but stage 8's last position"),
                  (False, "Plate sizes for 14 of 37", "the others have no size"), (True, "Times and round counts", "120 s each, 106 rounds")]
        for i, (ok, w, d) in enumerate(checks):
            detail += label(DX, BODY_Y + 88 + i * 88, DW, w if ok else tag(w, CAP), CAP if not ok else BODY, d)
        acts = [("Remove", ""), ("New", "targets"), *more, ("Open", "")]
    else:
        for i, (t, r, mm) in enumerate(CLUB):
            detail += label(DX, BODY_Y + 88 + i * 88, DW, f"{t}&nbsp;&nbsp;{r} m", BODY, f"plate {mm} mm")
        acts = [("Rename", ""), ("Remove", ""), ("New", "targets"), ("Open", "")]
    return screen(actions(acts) + status_lines3(extra=(("Wi-Fi", "quiet"),)) + title_of("Targets") + rows + detail)


def new_framed():
    """New: from a match book by an agent, who is told where the station is, or by hand. Also Targets itself while the
    card has none."""
    w = (CONTENT_W - 16) // 2
    x2 = CONTENT_X + w + 16
    words = lambda x, y, h, t: box(x, y, w, h, f'<div style="font-size:{BODY}px;line-height:42px;padding:0 20px">{t}</div>')
    agent = (label(CONTENT_X + 20, BODY_Y, w - 40, "From a match book", VALUE) +
             words(CONTENT_X, BODY_Y + 80, 300, "Your AI agent builds the stages. Give it the book and say: put this match on my "
                                                "planning station,<br>owmc-station-1234567.local") +
             switch_row(CONTENT_X, BODY_Y + BODY_ACT_H - 96, w, "Agents on the network", True, "may read and change matches at that name"))
    hand = (label(x2 + 20, BODY_Y, w - 40, "By hand", VALUE) +
            words(x2, BODY_Y + 80, 220, "A list of targets: each one's range, and its plate's width if you know it."))
    line = box(x2 - 9, BODY_Y, 2, BODY_ACT_H, "", f"background:{kit.GREY}")
    return screen(actions([("Start a list", "")]) + status_lines3(extra=(("Wi-Fi", "quiet"),)) + title_of("New targets") +
                  agent + hand + line)


def list_framed():
    """A list made by hand, open, by its own name; the open target's Holds a button to the resolver."""
    rows = [(f"{t}\u00a0\u00a0{r} m", list_holds(r), "", False, "") if i != 1 else
            (f"{t}&nbsp;&nbsp;" + kit.typed_within(str(r), " m"), list_holds(r), "", True, "") for i, (t, r, _) in enumerate(CLUB)]
    rows.append(("Wind", f"{kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s from 3:00", "", False, ""))
    r, mm = CLUB[1][1:]
    holds = holds_button(DX, DW, f"Holds, mil • at {r} m", list_holds(r))
    detail = holds + kit.field_row(DX, BODY_Y + 112, DW, 96, "Plate's width", f"{mm} mm", sub=f"{mm / r:.2f} mil")
    return screen(actions([("Remove", "T2"), ("Add", "a target"), ("Send", "to the rifle")]) + status_lines3() +
                  title_of("Club range") + list_rows_(rows) + detail)


B30_TITLE = "35.30 Targets: matches, and lists made by hand"
def B30():
    return (built(B30_TITLE, "The matches and the lists made by hand are one place, Targets. A list by hand is ranges and "
                             "plates; a match with its stages is built by an agent, and put right on the station.") +
            row(col(1280, frame_label("WHAT IS ON THE CARD, THE NEWEST FIRST, THE ONE IN USE TICKED"), sets_framed()), top=28) +
            row(col(1280, frame_label("A LIST MADE BY HAND PICKED: IT CAN BE RENAMED"), sets_framed(1)), top=48) +
            row(col(1280, frame_label("NEW: FROM A MATCH BOOK, OR BY HAND. TARGETS OPENS HERE WHILE THE CARD HAS NONE"), new_framed()), top=48) +
            row(col(1280, frame_label("A LIST OPEN, BY ITS OWN NAME; HOLDS ASKS THE RESOLVER WHAT IF"), list_framed()), top=48) +
            row(side("The word", "Targets is the place. Match is kept for a real one: its name, its stages, a change made at the "
                     "match. The match file and the agent's interface keep their names."),
                side("By hand, the simple version", "A name, ranges, plates' widths, one wind. A new list is named by its date, so "
                     "nothing has to be typed but the ranges. Up to ten targets, and it goes to the rifle as a stage does."),
                side("The rest is the agent's", "Positions, shot order, times, drawings, IPSC, several stages: a match file has "
                     "39 kinds of value for a stage and its targets, slow to type here and minutes for an agent with the book."),
                top=40) +
            row(side("Put right on the station", "What an agent built is still changed at the stage with no agent: ranges, aim, a "
                     "target pulled, the shot order, notes (35.3, 35.7, 35.10)."),
                side("Opened is in use", "Opening another loses nothing: each keeps its own record, and the rifle keeps its card "
                     "until Send."),
                side("Remove", "Asks first, then deletes it, the shooter's record of it too."), top=28) +
            row(side("One kind of file", "A list is a match file of one stage, marked as made by hand. An agent reads it as any match, "
                     "and can make a whole match of it, the ranges typed here kept."),
                side("What this costs", "A small club match with no agent is a list for each stage. Targets off to one side or "
                     "uphill need a stage's Aim, so an agent's match, or the resolver one at a time."),
                side("By keys", "T opens Targets and H the resolver, for holds, from any page. ↑ ↓ pick, Enter opens."), top=28))


# ---- 35.31, a stage waiting for Pull, said where the shooter looks --------------------------------------------------------

NOTICE_W, NOTICE_H = 84, 60             # from the unit's margin to 8 px short of the tilt box; ends 18 px over the dope's rows


def holds_notice(first="New", second="holds", arrow=0):
    """On the level, left of the tilt box in both rotations: the station sent something nobody has pulled, so the holds on
    show are not the newest. The box is the tilt box's; the arrow is the way to them."""
    up = ('<svg width="20" height="12" viewBox="0 0 22 13" style="display:block"><path d="M2.5 10.5 L11 3 L19.5 10.5" fill="none" '
          'stroke="#ff9800" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"></path></svg>')
    lines = "".join(f'<div style="display:flex;align-items:center;gap:6px">{words}{up if i == arrow else ""}</div>'
                    for i, words in enumerate((first, second)))
    return (f'<div style="position:absolute;left:8px;top:8px;width:{NOTICE_W}px;height:{NOTICE_H}px;box-sizing:border-box;'
            f'border:2px solid #fff;border-radius:22px;background:#000;color:#fff;display:flex;flex-direction:column;'
            f'align-items:center;justify-content:center;font-size:20px;line-height:24px">'
            f'{lines}</div>')


def on_screen(screen_, over):
    """`over` drawn on a unit's screen, last."""
    assert screen_.endswith("</div>")
    return screen_[:-len("</div>")] + over + "</div>"


def level_waiting(kind="P", fg="match", bg="level_level", angle="0", notice=None, **kw):
    import screens as unit
    return on_screen(unit.level(kind, bg, fg, angle, **kw), holds_notice() if notice is None else notice)


def stage_before(screen_):
    """The card still holding the stage before: board 35.27's drawing has stage 4's row on it."""
    return screen_.replace("113 m", "440 m").replace("U1.3", "U2.2")


def level_after():
    """The level once stage 4 is pulled: its one row."""
    import screens as unit
    html_ = unit.level("P", "level_level", "match", "0").replace("440 m", "113 m").replace("U2.2", "U1.3")
    assert "next B" in html_
    return html_.replace("next B", "")


def pull_on_level():
    """The way not taken: Pull itself on the level, at an action's size."""
    import screens as unit
    return on_screen(unit.level("P", "level_level", "match", "0"),
                     unit.button(8, 326, 264, 122, '<div style="text-align:center;line-height:34px"><div style="font-size:20px;'
                                 'line-height:24px">Stage 4</div>Pull</div>', "#f57c00", 34))


B31_TITLE = "35.31 A stage waiting for the rifle"
def B31():
    import screens as unit
    words = "font:400 16px/24px Inter,sans-serif;color:#2a2a2e"
    return (built(B31_TITLE, "The station says where on the rifle, and the rifle's level says that newer holds wait. Pull stays the "
                                "only thing that changes the card.") +
            row(col(1280, frame_label("ON THE RIFLE: FROM THE LEVEL TO THE CARD"), unit_row(
                unit_snap(level_waiting(), "<b>1. New holds wait,</b> beside the tilt box. A tap on it, or a swipe up, opens the dope "
                                           "card. The holds in use stay in sight."),
                unit_snap(stage_before(unit.dope_station("Stage 4, Port holes", "1 target, 2:00", True)),
                          "<b>2. The dope card,</b> as today, opened at its top: which stage, and Pull."),
                unit_snap(unit.dope_station("Stage 4, Port holes", "from the station", None),
                          "<b>3. Pulled,</b> as today: stage 4's holds replace the ones before."),
                unit_snap(level_after(), "<b>4. Back on the level:</b> the new holds, and no notice."))), top=28) +
            row(col(1280, frame_label("ON THE STATION, AFTER SEND: THE LAST ACTION SAYS WHERE PULL IS"), stage_framed("waiting")),
                top=48) +
            row(col(1280, frame_label("ON THE RIFLE: THE SAME PLACE ON EVERY LEVEL, OVER NO NUMBER"), unit_row(
                unit_snap(level_waiting("P", "dope", "level_right", "2"), "<b>With the dope card on the level.</b>"),
                unit_snap(level_waiting("P", "stream"), "<b>With the Kestrel's stream.</b>"),
                unit_snap(unit.level("P", "level_level", "match", "0", timer=True),
                          "<b>The timer armed, running or paused:</b> no notice until it is over."),
                f'<div style="width:280px;{words}"><b>One wording for all:</b> a stage, a list made by hand, or either sent again. The '
                f'dope card says which.<br><br><b>It comes in once,</b> in 200 ms, with no sound: a beep at a match is somebody\'s '
                f'timer.<br><br><b>With nothing sent,</b> or no station linked, the level is as today.</div>')), top=48) +
            row(unit_row(
                unit_snap(level_waiting("L", "match"), "<b>On its side.</b>"),
                unit_snap(level_waiting("L", "dope", "level_right", "2"), "<b>On its side, with the dope card.</b>")), top=36) +
            row(col(1280, frame_label("NOT BUILT"), unit_row(
                unit_snap(level_waiting(notice=holds_notice("Stage", "4", arrow=1)), "<b>The stage's number.</b> Drawn first. Somebody who had never "
                          "seen the unit took the old holds under it for stage 4's."),
                unit_snap(pull_on_level(), "<b>Pull on the level itself.</b> One press less, but it hides the holds, and a stray touch "
                                           "while shooting replaces the card."))), top=48))


# ---- 35.32, what the matchbook prints wrong, said on the station ---------------------------------------------------------

# (where, what, what the paper prints, what the station did, ticked): the words as agents write them (agent.md, 2026-12-23)
WRONG = [("Cover", "Rounds in all", "153 under the table, its lines add up to 151", "each stage's own count kept", False),
         ("Stage 1", "Time", "120 in the summary table, 105 sec on the stage's page",
          "no seconds set, both kept in the words; confirm with the match director", True),
         ("Stage 6", "T2's range", "@ 163, with no unit", "no range, 163 kept in T2's label", False),
         ("Stage 6", "Rounds", "20 on its page, 16 in the summary table", "left out, both kept in the words", False),
         ("Stage 9", "Targets", "T8 twice, so ten targets end at T9", "the second is T8b", False)]
LONG_PLATES = [("T1", 106, 100), ("T2", None, None), ("T3", 151, 150), ("T4", 196, 200)]
WRONG_H, WRONG_ROW_H = 96, 128


def wrong_on_stage(found, y):
    """The stage's mistakes in the matchbook, a button over the actions: two lines at most, then how many more."""
    lines = [f"{what}: {printed}" for _, what, printed, _, _ in found]
    if len(lines) > 2:
        lines = [lines[0], f"and {len(lines) - 1} more"]
    words = "".join(f'<div style="font-size:{CAP}px;line-height:34px;white-space:nowrap">{fit(w, CAP, CONTENT_W - 300)}</div>'
                    for w in lines)
    return card(CONTENT_X, y, CONTENT_W, WRONG_H,
                f'<div style="height:100%;display:flex;align-items:center;gap:24px;padding:0 20px;box-sizing:border-box">'
                f'<div style="flex:none">{tag("Matchbook", CAP)}</div><div style="min-width:0">{words}</div></div>')


def wrong_stage_framed():
    extra = wrong_on_stage([w for w in WRONG if w[0] == "Stage 6"], ACT_Y - 16 - WRONG_H)
    return stage_framed("ranges", LONG_PLATES, "Stage 6 • Long plates", extra=extra)


def wrong_list_framed():
    """Every mistake of the match, in its stages' order; a row a button that ticks it, as tall as its words."""
    out = ""
    for i, (where, what, printed, has, ticked) in enumerate(WRONG[:4]):
        ink = CAPTION if ticked else "#fff"
        tick = f'<div style="flex:none;width:28px">{kit.CHECK if ticked else ""}</div>'
        inner = (f'<div style="height:100%;display:flex;align-items:center;gap:12px;padding:0 16px;box-sizing:border-box">{tick}'
                 f'<div style="min-width:0">{stacked([(f"{where} • {what}", BODY, ink), (f"Paper: {printed}", CAP, ink), (f"Station: {has}", CAP, CAPTION)], pad=0)}'
                 f'</div></div>')
        out += card(CONTENT_X, BODY_Y + i * (WRONG_ROW_H + 16), CONTENT_W - 16 - SCROLL_W, WRONG_ROW_H, inner)
    bar = scroll_bar(CONTENT_X + CONTENT_W - SCROLL_W, BODY_Y, 4 * WRONG_ROW_H + 3 * 16, 0.0, 4 / len(WRONG))
    return screen(status_lines3() + title_of("Matchbook • 4 to check") + out + bar)


B32_TITLE = "35.32 What the matchbook prints wrong"
def B32():
    return (built(B32_TITLE, "A matchbook that says two things is found by the agent that builds the match. The station keeps every "
                             "one, and says them at the stage they are about.") +
            row(col(1280, frame_label("A STAGE WITH TWO: OVER ITS ACTIONS, WHERE THE SHOOTER'S OWN NOTES ALSO STAND"), wrong_stage_framed()), top=28) +
            row(col(1280, frame_label("A TAP ON IT: ALL OF THE MATCH'S. A TAP ON ONE TICKS IT, AND IT LEAVES ITS STAGE"), wrong_list_framed()), top=48) +
            row(col(1280, frame_label("TARGETS: THE SAME LIST, BEFORE THE DAY, TO TAKE TO THE MATCH DIRECTOR"), sets_framed(0, [("Matchbook", "4 to check")])), top=48) +
            row(side("Why", "T2 says Range?, and this says why: the paper prints 163 with no unit. At the match there is no agent to ask."),
                side("Ticked", "Asked, and settled. It stays in the list with its tick, and another tap takes the tick off. A corrected "
                     "match file keeps the ticks of what still reads the same."),
                side("Nothing wrong", "A stage, or a match, with nothing to check has no such button."), top=40) +
            row(side("Not on the match's cards", "A stage is opened before it is shot, and it says so there. A card says one thing: "
                     "what its stage still needs."),
                side("The words are the agent's", "What is wrong, what the paper prints, what the station did with it. On the stage a line too "
                     "long ends in …; in the list it is whole, its row as tall as it needs."),
                side("What it costs", "One page and one button. The table shows two rows fewer on a stage with something to check, "
                     "and scrolls."), top=28))


# ---- 35.33, the compass of the GNSS module: the unit's routine at the station's size (ADR-038) ---------------------------

def turn_picture(w, h, turn, percent):
    """How the station is held and turned, as the unit's pictures; round it the ring that fills."""
    cx, cy = w / 2, h / 2
    line = lambda x1, y1, x2, y2, c, sw, extra="": (f'<path d="M{cx + x1:.1f} {cy + y1:.1f} L{cx + x2:.1f} {cy + y2:.1f}" fill="none" '
                                                    f'stroke="{c}" stroke-width="{sw}" stroke-linecap="round" {extra}></path>')
    station = lambda x, y: (f'<rect x="{cx + x - 73}" y="{cy + y - 44}" width="146" height="88" rx="12" fill="{kit.GREY}" '
                            f'stroke="#fff" stroke-width="4"></rect>' + line(x - 22, y, x + 22, y, ORANGE, 8))

    def cycle(x, y, rx, ry, start, sw):
        out = ""
        for half in (0, 180):
            pts = [(x + rx * math.cos(math.radians(start + half + 6 * i)), y + ry * math.sin(math.radians(start + half + 6 * i)))
                   for i in range(24)]
            (x0, y0), (x1, y1) = pts[-2:]
            n = math.hypot(x0 - x1, y0 - y1)
            hx, hy, le = (x0 - x1) / n, (y0 - y1) / n, 3 * sw
            tx, ty = x1 - hx * le / 2, y1 - hy * le / 2
            d = "M" + " L".join(f"{cx + a:.1f} {cy + b:.1f}" for a, b in pts)
            out += (f'<path d="{d}" fill="none" stroke="{ORANGE}" stroke-width="{sw}" stroke-linecap="round"></path>'
                    f'<polygon points="{cx + tx:.1f},{cy + ty:.1f} {cx + tx + le * hx - .55 * le * hy:.1f},'
                    f'{cy + ty + le * hy + .55 * le * hx:.1f} {cx + tx + le * hx + .55 * le * hy:.1f},'
                    f'{cy + ty + le * hy - .55 * le * hx:.1f}" fill="{ORANGE}"></polygon>')
        return out
    dash = 'stroke-dasharray="10 10" stroke-linecap="butt"'
    round_ = 2 * math.pi * 194
    pic = {"still": line(-134, 56, 134, 56, CAPTION, 6) +
                    f'<path d="M{cx - 108} {cy + 48} l50 -52 h166 l-50 52 Z" fill="none" stroke="#fff" stroke-width="5" '
                    f'stroke-linejoin="round"></path>' + line(-18, 22, 18, 22, ORANGE, 8),
           "wheel": station(0, 0) + cycle(0, 0, 124, 124, -60, 8),
           "over": line(-150, 0, 150, 0, CAPTION, 4, dash) + station(-38, 0) + cycle(86, 0, 26, 60, -110, 7),
           "door": line(0, -130, 0, 130, CAPTION, 4, dash) + station(0, -32) + cycle(0, 66, 72, 24, 160, 7),
           "stand": line(-134, 52, 134, 52, CAPTION, 6) + station(0, 0)}["door" if turn == "round" else turn]
    return (f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" aria-hidden="true" style="display:block">'
            f'<circle cx="{cx}" cy="{cy}" r="194" fill="none" stroke="{BOOT_TRACK}" stroke-width="24"></circle>'
            f'<circle cx="{cx}" cy="{cy}" r="194" fill="none" stroke="{ORANGE}" stroke-width="24" '
            f'stroke-dasharray="{round_ * percent / 100:.1f} {round_:.1f}" transform="rotate(-90 {cx} {cy})"></circle>{pic}</svg>')


def field_gauge(name, ut, word, x=DX, w=DW):
    """The field's strength, and where it stands against the Earth's: the unit's limits, 20, 65 and 80 uT of 120."""
    bw = w - 288 - 20
    zones = "".join(f'<div style="position:absolute;left:{bw * a / 120:.0f}px;top:41px;width:{bw * (b - a) / 120:.0f}px;height:14px;'
                    f'background:{c}"></div>' for a, b, c in ((0, 20, kit.AMBER), (20, 65, CAPTION), (65, 80, kit.AMBER), (80, 120, kit.DANGER)))
    mark = (f'<div style="position:absolute;left:{bw * ut / 120 - 4:.0f}px;top:24px;width:8px;height:48px;border-radius:4px;'
            f'background:#fff"></div>')
    return value_box(x, BODY_Y, 288, name, f"{ut} µT • {word}") + box(x + 288, BODY_Y, bw, 96, zones + mark)


def compass_page(title_, left, words="", gauge="", acts=()):
    return screen(rail_actions(acts) + status_lines3() + title_of(title_) +
                  value_box(CONTENT_X, BODY_Y, LIST_W, *left) + gauge +
                  box(CONTENT_X + 20, BODY_Y + 128, CONTENT_W - 40, 96, words, f"font-size:{VALUE}px;line-height:46px"))


TURN_STEPS = {"still": ("Set it down", "Still", "On a table or the ground. Hands off until it beeps."),
              "wheel": ("Steering wheel", "1 of 3", "All the way round, like a steering wheel. It beeps when done."),
              "over": ("Somersault", "2 of 3", "Top away, all the way over and round. It beeps when done."),
              "door": ("Revolving door", "3 of 3", "All the way round, like a revolving door. It beeps when done."),
              "stand": ("Stand it up", "Still", "Upright, where you will use it. Hands off until it beeps."),
              "round": ("Once more round", "The last", "Turn it all the way round where it stands. It beeps when done.")}


def turn_framed(turn, percent):
    title_, count, words = TURN_STEPS[turn]
    return screen(status_lines3() + title_of(title_) +
                  kit.panel(CONTENT_X, BODY_Y, LIST_W, BODY_H, lambda w, h: turn_picture(w, h, turn, percent)) +
                  box(DX + 20, BODY_Y + 160, DW - 40, 48, count, f"font-size:{VALUE}px;line-height:48px;color:{CAPTION}") +
                  box(DX + 20, BODY_Y + 224, DW - 40, 128, words, "font-size:48px;line-height:58px"))


def motion_detail(source="the GNSS module", low=None):
    known = source != "none"
    half = (DW - 16) // 2
    low = low or (value_box(DX, BODY_Y + 336, half, "Compass • accuracy High", "Calibrated, 53 µT") +
                  value_box(DX + half + 16, BODY_Y + 336, half, "Field now", "51 µT"))
    return (value_box(DX, BODY_Y, DW, "From", source) +
            value_box(DX, BODY_Y + 112, DW, "Its back's inclination", "+2.0°" if known else "—") +
            value_box(DX, BODY_Y + 224, DW, "Turned since it started • clockwise", "24°" if known else "—") + low)


def motion_framed_33(source="the GNSS module", low=None, act="about a minute"):
    line = f"from {source}" if source != "none" else "no sensor"
    return settings_framed(detail=motion_detail(source, low), acts=[("Calibrate", act, False)] if act else [],
                           **groups("Motion sensor", 1, Motion_sensor=line))


B33_TITLE = "35.33 The compass, with the GNSS module"
def B33():
    again = [("Try again", "", True)]
    halves = [("START: SET DOWN FOR 3 S", turn_framed("still", 40)), ("THEN THREE FULL TURNS, EITHER WAY ROUND", turn_framed("wheel", 62)),
              ("THE SECOND", turn_framed("over", 20)), ("THE THIRD", turn_framed("door", 85)),
              ("THEN STOOD WHERE IT IS USED, 3 S", turn_framed("stand", 40)), ("AND TURNED ONCE MORE", turn_framed("round", 62)),
              ("A PASS IS KEPT BY ITSELF", compass_page("Pass", ("Accuracy", "High"), "Its bearings held within 7° all the way round.",
                                                        gauge=field_gauge("Field • steady to 0.3 µT", 53, "Clear"),
                                                        acts=[("Done", "saved", True)])),
              ("NEAR METAL: KEPT ONLY IF THE SHOOTER SAYS SO",
               compass_page("Strong field", ("Compass", "Not saved yet"), "Move away from metal.", field_gauge("Field", 97, "Strong"),
                            [("Save", "", False), *again])),
              ("NOT GOOD ENOUGH: THE LAST ONE STAYS",
               compass_page("Not steady", ("Compass", "Old calibration kept"),
                            "The field changed by 3.1 µT (limit 2.5) as it turned. Move away from metal.", acts=again)),
              ("NOT THE PLACE, NOR MUCH THE TURNING",
               compass_page("Did not settle", ("Compass", "Old calibration kept"),
                            "The compass and motion sensor disagree by 24°. Try once more, slower. The same again is a fault, "
                            "not your turning.", acts=again)),
              ("A MODULE STILL SET AS M5STACK'S OWN EXAMPLE HAS IT",
               motion_framed_33("none", value_box(DX, BODY_Y + 336, DW, "GNSS module", "set its switch to 0x69"), None))]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:28px 40px;width:1280px">'
            f'{"".join(kit._half(t, scr) for t, scr in halves)}</div>')
    return (built(B33_TITLE, "The unit's calibration, its screens and its words, at the station's size. Without the module nothing "
                             "of this is there.") +
            row(col(1280, frame_label("SETTINGS, MOTION SENSOR, WITH THE MODULE ON"), motion_framed_33()), top=28) +
            row(col(1280, frame_label("CALIBRATE: WHERE TO STAND, AND THE FIELD THERE"),
                    compass_page("Compass", ("Compass", "Calibrated, 53 µT"), "Outdoors, away from the rifle.",
                                 field_gauge("Field here", 51, "Clear"), [("Start", "about a minute", True)])), top=48) +
            row(grid, top=48))


# ---- 35.34, a rifle's velocity from the Garmin Xero (ADR-040) --------------------------------------------------------------

# One session's shots, made up: 40 gr .22 LR, the first two from a cold, clean barrel
XERO_SHOTS = [308.1, 309.4, 314.6, 311.9, 315.8, 312.2, 317.0, 313.4, 310.7, 314.1,
              316.3, 312.8, 309.9, 313.7, 315.2, 311.3, 318.1, 313.0, 314.9, 312.5]
XERO_FEW = [309.2, 317.4, 313.1]
XERO_OTHERS = [826.4, 829.9, 831.2, 828.0, 827.1, 830.6, 829.3, 832.0, 828.8, 827.7, 830.1, 829.5]     # another rifle's
T_95 = {3: 4.303, 12: 2.201, 20: 2.093}             # Student's t: how far an average of so few may be off, 19 times in 20
TITLE_34 = f"From the Xero • {kit.RIFLE}"


def session_numbers(v):
    """The average, the spread as the Xero gives it (over n), and what the average is sure to: never under its 0.1%."""
    n, mean = len(v), sum(v) / len(v)
    squares = sum((x - mean) ** 2 for x in v)
    return mean, (squares / n) ** 0.5, max(T_95[n] * (squares / (n - 1) / n) ** 0.5, mean * 0.001)


def shots_chart(w, h, v):
    """The session's shots in the order they were fired; the line is their average."""
    x0, x1, y0, y1 = 92, w - 32, 40, h - 56
    mean, lo, hi = sum(v) / len(v), min(v), max(v)
    X = lambda i: (x0 + x1) / 2 if len(v) == 1 else x0 + 24 + i * (x1 - x0 - 48) / (len(v) - 1)
    Y = lambda s: y1 - (s - lo) / (hi - lo) * (y1 - y0)
    out = [f'<line x1="{x0}" y1="{Y(s):.0f}" x2="{x1}" y2="{Y(s):.0f}" stroke="#303033" stroke-width="2"></line>'
           f'<text x="{x0 - 16}" y="{Y(s) + 8:.0f}" text-anchor="end" font-size="24" fill="#bdbdbd">{s:.0f}</text>' for s in (lo, hi)]
    out.append(f'<line x1="{x0}" y1="{Y(mean):.0f}" x2="{x1}" y2="{Y(mean):.0f}" stroke="{ORANGE}" stroke-width="4"></line>')
    for i, s in enumerate(v):
        out.append(f'<circle cx="{X(i):.0f}" cy="{Y(s):.0f}" r="9" fill="#fff"></circle>')
    for i in sorted({0, len(v) // 2 - 1, len(v) - 1} if len(v) > 9 else range(len(v))):
        out.append(f'<text x="{X(i):.0f}" y="{h - 14}" text-anchor="middle" font-size="24" fill="#bdbdbd">{i + 1}</text>')
    return f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" style="display:block">{"".join(out)}</svg>'


XERO_SESSIONS = [("Today, 15:20", "20 shots • 313 m/s"), ("Today, 14:52", "3 shots • 313 m/s"),
                 ("28 Dec, 10:41", "12 shots • 829 m/s"), ("28 Dec, 10:05", "5 shots • 831 m/s")]


def sessions_framed(v=XERO_SHOTS, open_=0, used=None, reading=False, cut=False):
    mean, spread, sure = session_numbers(v)
    shown = XERO_SESSIONS[:3] if reading else XERO_SESSIONS
    rows = list_rows_([(w, sub, TICK if i == used else "&nbsp;", i == open_, "") for i, (w, sub) in enumerate(shown)],
                      scrolled=None if reading else (0, 4 / 49))
    if reading:
        rows += card(CONTENT_X, BODY_Y + 3 * 112, LIST_ROW_W, 96, stacked(
            [("Reading the sessions" + kit.WORKING, BODY, "#fff"), ("3 of 49", CAP, CAPTION)], pad=16), tap=False)
    vals = [("Average", f"{mean:.0f} m/s"), ("Sure to about", f"{sure:.1f} m/s"), ("Spread, SD", f"{spread:.1f} m/s"),
            ("Shots", str(len(v)))]
    detail = "".join(value_box(DX + (i % 2) * (HALF + 16), BODY_Y + (i // 2) * 112, HALF, *c) for i, c in enumerate(vals))
    detail += kit.panel(DX, BODY_Y + 224, DW, BODY_ACT_H - 224, lambda w, h: shots_chart(w, h, v))
    acts = [("Back to the Kestrel’s", "319 m/s", False)] if used is not None else []
    if cut:
        acts.append(("Try again", "12 of 49 read", False))
    if used != open_:
        acts.append((f"Use {mean:.0f} m/s", "was 319 m/s", True))
    return screen(rail_actions(acts) + status_lines3() + title_of(TITLE_34) + rows + detail)


def sessions_looking():
    looking = card(CONTENT_X, BODY_Y, LIST_ROW_W, 96, stacked([("Looking for the Xero" + kit.WORKING, BODY, "#fff"),
                                                               ("on, and near", CAP, CAPTION)], pad=16), tap=False)
    return screen(status_lines3() + title_of(TITLE_34) + looking)


def xero_rifle_framed(measured=False):
    """The rifle in use on its page: with a Xero paired, one action more."""
    find = kit.find_box(CONTENT_X, BODY_Y, LIST_ROW_W, "", "")
    velocity = "313 m/s" if measured else "319 m/s"
    rows = list_rows_([(kit.RIFLE, f"{velocity} • zero 50 m • used today", TICK, True, ""),
                       ("6.5cm-140-24", "863 m/s • zero 97 m • 2 Dec", "&nbsp;", False, "")], top=BODY_Y + 112)
    vals = [("Velocity • Xero, 20 shots, today", "313 m/s, was 319") if measured else ("Velocity", velocity), ("Zero", "50 m"),
            ("Sight height", "52 mm"), ("Twist", "1:16 in, right"), ("Drag", "G1 0.138"), ("Bullet", "40 gr • 0.224 in")]
    detail = label(DX, BODY_Y, DW, kit.RIFLE, sub="from the Kestrel 5700 • 2 Dec")
    detail += "".join(value_box(DX + (i % 2) * (HALF + 16), BODY_Y + 88 + (i // 2) * 112, HALF, *v) for i, v in enumerate(vals))
    acts = [("Remove", "", False), ("Add a rifle", "", False), ("True it", "from where it hits", False),
            ("From the Xero", "its measured velocity", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Rifles") + find + rows + detail)


def xero_pairing(lines, acts=()):
    words = stacked(lines, pad=0, align="center", gap=16)
    return screen(rail_actions(list(acts)) + status_lines3() + title_of("Pair a Xero") +
                  box(CONTENT_X, BODY_Y, CONTENT_W, BODY_ACT_H, words))


def xero_page(body, acts, title_="Xero C1 Pro"):
    return screen(rail_actions(acts) + status_lines3() + title_of(title_) + body)


def chronograph_row(value, sub):
    return links_groups((UNIT_N, "connected")) + kit.field_row(DX, BODY_Y + 224, DW, 96, "Chronograph", value, sub=sub)


B34_TITLE = "35.34 A rifle’s velocity from the Xero"
def B34():
    links = dict(Links="rifle, Kestrel, Xero")
    halves = [("PAIRED ONCE: SETTINGS, LINKS", settings_framed(detail=chronograph_row("None", "tap to pair one"), **groups("Links"))),
              ("A TAP ON IT LOOKS FOR A XERO READY TO PAIR",
               xero_pairing([("On the Xero: Settings, Connectivity, Pair phone", BODY, CAPTION),
                             ("Looking for it" + kit.WORKING, BODY, "#fff")])),
              ("THE NUMBER, THE SAME ON BOTH", xero_pairing([("On the Xero, the same number?", BODY, CAPTION), ("482 913", kit.HOLD, "#fff")],
                                                           [("No", "", False), ("Yes", "", True)])),
              ("PAIRED", settings_framed(detail=chronograph_row("Xero C1 Pro", "paired"), **groups("Links", **links))),
              ("ITS PAGE", xero_page(value_box(CONTENT_X, BODY_Y, (CONTENT_W - 16) // 2, "Paired", "Today"), [("Forget", "", False)])),
              ("THE RIFLE IN USE HAS ONE ACTION MORE", xero_rifle_framed()),
              ("IT IS HEARD WITHIN A QUARTER OF A MINUTE", sessions_looking()),
              ("THE SESSIONS AS THEY ARRIVE, THE NEWEST OPEN", sessions_framed(reading=True)),
              ("A FEW SHOTS SAY LITTLE, AND THE PAGE SAYS SO", sessions_framed(XERO_FEW, open_=1)),
              ("ANOTHER RIFLE’S SESSION: THE CHANGE GIVES IT AWAY", sessions_framed(XERO_OTHERS, open_=2)),
              ("USED: THE RIFLE SAYS WHERE IT IS FROM", xero_rifle_framed(True)),
              ("OPENED AGAIN: THE ONE IN USE IS TICKED, AND THE WAY BACK", sessions_framed(used=0)),
              ("GONE ON THE WAY: WHAT CAME CAN BE USED, THE REST ASKED FOR AGAIN", sessions_framed(cut=True)),
              ("NOT HEARD", xero_page(label(CONTENT_X + 20, BODY_Y, CONTENT_W - 40, "The Xero does not answer", sub="Is it on, and near?"),
                                      [("Try again", "", True)], TITLE_34)),
              ("ITS PAIRING LOST", xero_page(label(CONTENT_X + 20, BODY_Y, CONTENT_W - 40, "The Xero does not know this station any more",
                                                   sub="Pair it again: a new number on both"), [("Pair it again", "", True)], TITLE_34))]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:28px 40px;width:1280px">'
            f'{"".join(kit._half(t, scr) for t, scr in halves)}</div>')
    return (built(B34_TITLE, "The Xero measures, the station reads. A session picked on the rifle’s page gives the rifle its "
                                "velocity, kept beside the Kestrel’s record as a trued one is. Read when asked, and nothing on the "
                                "Xero is changed. For ADR-040.") +
            row(col(1280, frame_label("FROM THE XERO: ITS SESSIONS, THE OPEN ONE’S SHOTS, AND WHAT THEIR AVERAGE IS SURE TO"),
                    sessions_framed()), top=28) +
            row(grid, top=48))


# ---- 35.35, the GNSS module's satellite receiver (ADR-039) -----------------------------------------------------------------

def gnss_line(state, words="GNSS"):
    """The receiver in the status, a link's three states with a satellite's drawing: off, grey with a slash; searching,
    orange; a position held, green with two waves, and how good it is."""
    c = {"off": kit.OFF, "search": ORANGE, "fix": kit.LIVE}[state]
    icon = (f'<g transform="rotate(-45 12 12)" fill="none" stroke="{c}" stroke-width="2.4" stroke-linejoin="round">'
            f'<rect x="9" y="8" width="6" height="8" rx="1"></rect><rect x="1.5" y="9" width="5" height="6"></rect>'
            f'<rect x="17.5" y="9" width="5" height="6"></rect><path d="M6.5 12 L9 12 M15 12 L17.5 12"></path></g>')
    if state == "off":
        icon += f'<path d="M3 3 L21 21" stroke="{c}" stroke-width="2.6" stroke-linecap="round"></path>'
    waves = (f'<svg width="14" height="26" viewBox="0 0 14 26" aria-hidden="true" style="display:block">'
             f'<path d="M2 8 Q6 13 2 18 M7 5 Q13 13 7 21" fill="none" stroke="{c}" stroke-width="2.4" '
             f'stroke-linecap="round"></path></svg>' if state == "fix" else '<div style="width:14px"></div>')
    return (f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit._svg(26, icon)}{waves}'
            f'<div style="font-size:{CAP}px;line-height:28px;color:{CAPTION if state == "off" else "#fff"};margin-left:4px">'
            f'{words}</div></div>')


GNSS_STATES = {"off": ("off", "GNSS", "off"), "search": ("search", "GNSS", "searching, 5 satellites"),
               "fix": ("fix", "±4 m", "±4 m, 14 satellites"), "silent": ("off", "GNSS", "set its switches TX 1 and RX 1 to ON")}


def corner_35(state):
    """The corner's sheet with a fourth switch."""
    page_ = first_page(status=status_lines3(extra=(("GNSS", GNSS_STATES[state][:2]),)))
    inner = page_[page_.index(">") + 1:page_.rindex("</div>")]
    w, h, bw = SHEET_W - 32, 16 + 5 * 112, (SHEET_W - 64) // 3
    rows = CORNER_ON + [("GNSS", state != "off", GNSS_STATES[state][2])]
    sheet = "".join(kit.switch_row(16, 16 + i * 112, w, name, on, sub) for i, (name, on, sub) in enumerate(rows))
    for i, words in enumerate(("Close", "Restart", "Switch off")):
        sheet += card(16 + i * (bw + 16), 16 + 4 * 112, bw, 96, centred(words, BODY, kit.ON if i == 2 else "#fff"),
                      kit.DANGER if i == 2 else kit.GREY)
    return (inner + '<div style="position:absolute;inset:0;background:rgba(0,0,0,.45)"></div>' +
            box((1280 - SHEET_W) // 2, (720 - h) // 2, SHEET_W, h, sheet, kit.glass()))


def gnss_framed(state):
    """Settings, GNSS: its switch, then what it knows; only what was read."""
    half = (DW - 16) // 2
    at = lambda i: BODY_Y + i * 112
    out = kit.switch_row(DX, at(0), DW, "GNSS", state != "off", GNSS_STATES[state][2])
    if state == "fix":
        out += (value_box(DX, at(1), DW, "Position", "45.01234° S, 169.01234° E") +
                value_box(DX, at(2), half, "Height above the sea", "42 m") + value_box(DX + half + 16, at(2), half, "Accuracy", "±4 m") +
                value_box(DX, at(3), half, "Satellites", "14 of 22") + value_box(DX + half + 16, at(3), half, "Time", "10:42:07"))
    elif state == "search":
        out += value_box(DX, at(1), DW, "Position", "No position yet") + value_box(DX, at(2), half, "Satellites", "0 of 5")
    rows = [("Links", "rifle, Kestrel"), ("GNSS", GNSS_STATES[state][2]), ("Sound", "volume 50%"), ("Power", "82%"),
            ("Motion sensor", "from the GNSS module")]
    return settings_framed("GNSS", out, rows=rows, scrolled=(2 / 9, 5 / 9), extra=(("GNSS", GNSS_STATES[state][:2]),))


B35_TITLE = "35.35 GNSS: on and off, its status, and what Weather takes from the module"
def B35():
    halves = [
        ("SETTINGS, GNSS: SEARCHING", gnss_framed("search")), ("OFF", gnss_framed("off")),
        ("A NEW MODULE: ITS SWITCHES COME OFF", gnss_framed("silent")),
        ("WEATHER BY HAND: THE PRESSURE AND THE LATITUDE FROM THE MODULE, UNTIL TYPED",
         weather_framed(gnss=GNSS_STATES["fix"][:2], hand=True))]
    grid = (f'<div style="display:flex;flex-wrap:wrap;gap:28px 40px;width:1280px">'
            f'{"".join(kit._half(t, scr) for t, scr in halves)}</div>')
    return (built(B35_TITLE, "The receiver has its own switch; the module's compass goes on without it. Without the module "
                                "nothing of this is there.") +
            row(col(1280, frame_label("THE STATUS LINE, IN THE CORNER'S FREE PLACE: HOW GOOD THE POSITION IS"),
                    first_page(status=status_lines3(extra=(("GNSS", GNSS_STATES["fix"][:2]),)))), top=28) +
            row("".join(kit._half(t, first_page(status=status_lines3(extra=(("GNSS", GNSS_STATES[k][:2]),))))
                        for t, k in (("SEARCHING", "search"), ("OFF", "off"))), top=48) +
            row(col(1280, frame_label("THE CORNER, OPENED: A FOURTH SWITCH"), screen(corner_35("fix"))), top=48) +
            row(col(1280, frame_label("SETTINGS, GNSS: A POSITION HELD"), gnss_framed("fix")), top=48) +
            row(grid, top=48))


BOARDS = [("35.0_station_tree", "StationTree", B0T_TITLE, B0T),
          ("35.0_station_first", "StationFirst", B0F_TITLE, B0F),
          ("35.1_station_match", "StationMatch", B1_TITLE, B1),
          ("35.2_station_stage", "StationStage", B2_TITLE, B2),
          ("35.10_station_plan", "StationPlan", B10_TITLE, B10),
          ("35.3_station_ranges", "StationRanges", B3_TITLE, B3),
          ("35.7_station_change", "StationChange", B7_TITLE, B7),
          ("35.15_station_timer", "StationTimer", B15_TITLE, B15),
          ("35.16_station_truing", "StationTruing", B16_TITLE, B16),
          ("35.14_station_ipsc", "StationIpsc", B14_TITLE, B14),
          ("35.13_station_practice", "StationPractice", B13_TITLE, B13),
          ("35.4_station_weather", "StationWeather", B4_TITLE, B4),
          ("35.5_station_rifles", "StationRifles", B5_TITLE, B5),
          ("35.12_station_settings", "StationSettings", B12_TITLE, B12),
          ("35.17_station_ideas", "StationIdeas", B17_TITLE, B17),
          ("35.18_station_frame", "StationFrame", B18_TITLE, B18),
          ("35.8_station_keys", "StationKeys", B8_TITLE, B8),
          ("35.9_station_extremes", "StationExtremes", B9_TITLE, B9),
          ("35.11_station_motion", "StationMotion", B11_TITLE, B11),
          ("35.20_station_rail_moods", "StationRailMoods", B20_TITLE, B20),
          ("35.22_station_agent", "StationAgent", B22_TITLE, B22),
          ("35.23_station_start", "StationStart", B23_TITLE, B23),
          ("35.24_station_apps", "StationApps", B24_TITLE, B24),
          ("35.25_station_networks", "StationNetworks", B25_TITLE, B25),
          ("35.26_station_missing", "StationMissing", B26_TITLE, B26),
          ("35.27_station_link", "StationLink", B27_TITLE, B27),
          ("35.28_station_corner", "StationCorner", B28_TITLE, B28),
          ("35.29_station_resolver", "StationResolver", B29_TITLE, B29),
          ("35.30_station_targets", "StationTargets", B30_TITLE, B30),
          ("35.31_station_waiting", "StationWaiting", B31_TITLE, B31),
          ("35.32_station_matchbook", "StationMatchbook", B32_TITLE, B32),
          ("35.33_station_compass", "StationCompass", B33_TITLE, B33),
          ("35.34_station_xero", "StationXero", B34_TITLE, B34),
          ("35.35_station_gnss", "StationGnss", B35_TITLE, B35)]
