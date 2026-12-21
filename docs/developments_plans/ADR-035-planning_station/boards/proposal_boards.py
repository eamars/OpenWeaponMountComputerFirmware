"""ADR-035's proposal boards: the station's pages the owner asked to see mapped (2026-12-18), drawn with the same kit
as the agreed boards (station_boards.py) and marked as proposals until the owner approves them.

Drawn by station_boards.py, which lists these boards after its own; not run by itself."""
import pathlib
import station_boards as kit
from layout import col, head, note, row, title
from station_boards import (BODY, CAP, CAPTION, CURRENT, CW, EDGE, GAP, ORANGE, VALUE, X0, action, back, box, card,
                            centred, choice, key_strip, page_title, rail, screen, stacked, tag)


def proposal(text, sub):
    """A board's title, marked a proposal: drawn for the owner to judge, not yet approved."""
    mark = ('<span style="display:inline-block;margin-left:16px;padding:2px 12px;border-radius:8px;background:#ffcf4d;'
            'color:#161616;font-size:18px;font-weight:600;vertical-align:4px">Proposal, not approved</span>')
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


def bay(w, h, route=ROUTE, here=None, numbers=True):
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
    for n, p_, _ in route or []:
        x, y = pt(p_)
        fill = kit.CURRENT if n == here else "#fff"
        out.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="20" fill="{fill}" stroke="#fff" stroke-width="3"></circle>'
                   f'<text x="{x:.0f}" y="{y + 9:.0f}" text-anchor="middle" font-size="26" font-weight="600" '
                   f'fill="{"#fff" if n == here else "#121214"}">{n}</text>')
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
               f'stroke="#fff" stroke-width="4" stroke-dasharray="10 8"></path>')
    return f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" style="display:block">{"".join(out)}</svg>'


SHOT = [("1", "Log", "08:12", "1.6 / 2.4 from 3:00", "8 of 10"), ("2", "Rungs", "08:31", "2.0 / 3.0 from 3:00", "9 of 10"),
        ("3", "Prone", "08:55", "2.4 / 3.5 from 2:30", "6 of 10"), ("4", "Port holes", "09:20", "2.0 / 3.5 from 3:00",
                                                                     "7 of 10")]


RAIL_X, RAIL_W_ = 1056, 208              # the rail, on the right: wide enough for an action's words at 32 px
ACTION_H, ACTIONS = 96, 4                # at most four actions, each the station's smallest button
STATUS_Y, STATUS_ROW, STATUS_ROWS = 464, 40, 6        # under the actions, to the bottom edge: 6 rows of 40
CONTENT_X, CONTENT_Y, CONTENT_W, CONTENT_H = 16, 16, 1024, 688
TITLE_H, BACK_W = 96, 96                 # the content's first line: Back, then the page's title
BODY_Y = CONTENT_Y + TITLE_H + 16        # under it, everything the page shows: 1024 x 576
BODY_H = CONTENT_Y + CONTENT_H - BODY_Y
TITLE_X, TITLE_W = CONTENT_X + BACK_W + 16, CONTENT_W - BACK_W - 16
assert 16 + ACTIONS * (ACTION_H + 16) == STATUS_Y and STATUS_Y + STATUS_ROWS * STATUS_ROW == 704
assert CONTENT_X + CONTENT_W + 16 == RAIL_X and RAIL_X + RAIL_W_ == 1264

FRAME_PLACES = [("Main action", f"{RAIL_W_} × {ACTION_H}", "Action 1, in orange: the page's main action. A page has "
                                                             "one or none."),
                (f"Action 2 to {ACTIONS}", f"{RAIL_W_} × {ACTION_H}",
                 "One action the page's content offers: a verb at 32 px, a second line at 24 px. Never an on/off "
                 "switch: that is a choice of two in the content."),
                (f"Status 1 to {STATUS_ROWS}", f"{RAIL_W_} × {STATUS_ROW}",
                 "One link (the rifle's unit, the Kestrel, the timer) or the battery: its icon and words at 24 px. "
                 "Numbered from the bottom: Status 1, the battery, at the rail's foot; each link above the last."),
                ("Back", f"{BACK_W} × {TITLE_H}", "To the page before; Esc too. Not on the first page."),
                ("Title", f"{TITLE_W} × {TITLE_H}", "The page's name: one line at 32 px."),
                ("Content", f"{CONTENT_W} × {BODY_H}", "Everything the page shows."),
                ("Background", "1280 × 720", "One picture under the whole screen behind a thick wash: the page's "
                 "text and parts sit on it. No box marks the content off."),
                ("The rail's glass", "224 × 704", "Floating on the background 8 from its edges, the picture through it "
                 "with more of its colour, a light edge. Nothing slides under it, so it is baked into the picture."),
                ("A picture", "its place", "On a lighter shade of the background, never a white box."),
                ("Floating", "a dialog, a keypad, a list", "Glass over the page, its blur made once as it opens.")]
FIRST_PLACES = [("Title", f"{CONTENT_W} × {TITLE_H}", "The first page has no Back: its title takes the whole line."),
                ("Place 1 to 8", f"{(CONTENT_W - 48) // 4} × {(BODY_H - 16) // 2}",
                 "A place to go (a match, the weather, the rifles, settings): its icon and name at 32 px. A page "
                 "is at most three steps from here; one that sets a thing and goes back (Aim, North) a fourth.")]


def slot(x, y, w, h, words="", style=""):
    """A placeholder: a place in the frame, its name and size written in it."""
    return box(x, y, w, h, f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;'
                           f'justify-content:center;font-size:{CAP}px;line-height:28px;color:{CAPTION}">{words}</div>',
               f"border:2px dashed #757575;border-radius:22px;box-sizing:border-box;"
               f"{f'background:{kit.paper(0.8)};' if kit.SKIN != 'standard' and x < CONTENT_X else ''}{style}")


def rail_slots(words, main=True):
    """The rail's actions; the first, if main, is the page's main action, in orange."""
    return "".join(slot(RAIL_X, 16 + i * (ACTION_H + 16), RAIL_W_, ACTION_H,
                        f'<span style="color:{kit.MAIN}">{w}<br>{RAIL_W_} × {ACTION_H}</span>' if main and i == 0
                        else f"{w}<br>{RAIL_W_} × {ACTION_H}",
                        f"border-color:{kit.MAIN}" if main and i == 0 else "")
                   for i, w in enumerate(words))


def title_line(back=True):
    if not back:
        return slot(CONTENT_X, CONTENT_Y, CONTENT_W, TITLE_H, f"Title  ·  {CONTENT_W} × {TITLE_H}")
    return (slot(CONTENT_X, CONTENT_Y, BACK_W, TITLE_H, f"Back<br>{BACK_W} × {TITLE_H}") +
            slot(TITLE_X, CONTENT_Y, TITLE_W, TITLE_H, f"Title  ·  {TITLE_W} × {TITLE_H}"))


def frame_parts(content_words=True, actions=("Main action", "Action 2", "Action 3", "Action 4"), main=True,
                back=True, body=None):
    content = body if body is not None else slot(CONTENT_X, BODY_Y, CONTENT_W, BODY_H,
                                                 f"Content<br>{CONTENT_W} × {BODY_H}" if content_words else "")
    return rail_slots(actions, main) + status_rows() + title_line(back) + content


def first_page_screen():
    w, h = (CONTENT_W - 48) // 4, (BODY_H - 16) // 2
    places = "".join(slot(CONTENT_X + c * (w + 16), BODY_Y + r * (h + 16), w, h, f"Place {r * 4 + c + 1}<br>{w} × {h}")
                     for r in range(2) for c in range(4))
    return screen(frame_parts(back=False, body=places))


def frame_screen():
    return screen(frame_parts())


def places_rows(places):
    cell = "padding:8px 16px 8px 0;border-bottom:1px solid #d8d8dc;vertical-align:top;font-size:15px;color:#2a2a2e"
    rows = "".join(f'<tr><td style="{cell};width:160px"><b>{n}</b></td><td style="{cell};width:120px">{size}</td>'
                   f'<td style="{cell}">{what}</td></tr>' for n, size, what in places)
    return f'<table style="width:1280px;border-collapse:collapse;font-family:Inter,sans-serif">{rows}</table>'


def places_table():
    cell = "padding:8px 16px 8px 0;border-bottom:1px solid #d8d8dc;vertical-align:top;font-size:15px;color:#2a2a2e"
    rows = "".join(f'<tr><td style="{cell};width:160px"><b>{n}</b></td><td style="{cell};width:120px">{size}</td>'
                   f'<td style="{cell}">{what}</td></tr>' for n, size, what in FRAME_PLACES)
    return f'<table style="width:1280px;border-collapse:collapse;font-family:Inter,sans-serif">{rows}</table>'


# ---- 35.18, the frame of a question -------------------------------------------------------------------------------------
# The same frame: the content is the question, and the rail holds its answers in place of the actions.

QUESTION_H = 112                         # the question: two lines at 32 px at most
DETAIL_Y = BODY_Y + QUESTION_H + 16      # under it, what each answer does
DETAIL_H = CONTENT_Y + CONTENT_H - DETAIL_Y

QUESTION_PLACES = [(f"Answer 1 to {ACTIONS}", f"{RAIL_W_} × {ACTION_H}",
                    "One answer: its words at 32 px, a second line at 24 px."),
                   (f"Status 1 to {STATUS_ROWS}", f"{RAIL_W_} × {STATUS_ROW}", "As on every page."),
                   ("Back, title", f"{BACK_W} × {TITLE_H}, {TITLE_W} × {TITLE_H}",
                    "As on every page; Back leaves the question unanswered, as Esc does."),
                   ("Question", f"{CONTENT_W} × {QUESTION_H}", "The question: at most two lines at 32 px."),
                   ("What it does", f"{CONTENT_W} × {DETAIL_H}", "What the answers change: lines at 24 px.")]


def status_rows():
    """The status lines, numbered from the bottom: Status 1 at the rail's foot, the last innermost."""
    return kit.status_veil(704 - STATUS_ROWS * STATUS_ROW) + "".join(slot(RAIL_X, 704 - (i + 1) * STATUS_ROW, RAIL_W_, STATUS_ROW,
                        f"Status {i + 1}  ·  {RAIL_W_} × {STATUS_ROW}",
                        "border-radius:0;border-width:1px 2px;" if 0 < i < STATUS_ROWS - 1 else
                        ("border-radius:0 0 12px 12px;border-top-width:1px;" if i == 0 else
                         "border-radius:12px 12px 0 0;border-bottom-width:1px;"))
                   for i in range(STATUS_ROWS))


def question_screen():
    content = (slot(CONTENT_X, BODY_Y, CONTENT_W, QUESTION_H, f"Question<br>{CONTENT_W} × {QUESTION_H}") +
               slot(CONTENT_X, DETAIL_Y, CONTENT_W, DETAIL_H, f"What it does<br>{CONTENT_W} × {DETAIL_H}"))
    return screen(frame_parts(actions=[f"Answer {i + 1}" for i in range(ACTIONS)], main=False, body=content))


def question_table():
    cell = "padding:8px 16px 8px 0;border-bottom:1px solid #d8d8dc;vertical-align:top;font-size:15px;color:#2a2a2e"
    rows = "".join(f'<tr><td style="{cell};width:160px"><b>{n}</b></td><td style="{cell};width:120px">{size}</td>'
                   f'<td style="{cell}">{what}</td></tr>' for n, size, what in QUESTION_PLACES)
    return f'<table style="width:1280px;border-collapse:collapse;font-family:Inter,sans-serif">{rows}</table>'


# ---- 35.18, the frame of an action that can't be undone: a dialog over the page, the page blurred behind it --------

DIALOG_W, DIALOG_H = 640, 400
DIALOG_X, DIALOG_Y = (1280 - DIALOG_W) // 2, (720 - DIALOG_H) // 2
D_PAD, D_TITLE_H, D_DETAIL_H, D_BUTTON_H = 16, 80, 160, 96
D_BUTTON_W = (DIALOG_W - 3 * D_PAD) // 2                  # the two buttons the same size: 296
assert 4 * D_PAD + D_TITLE_H + D_DETAIL_H + D_BUTTON_H == DIALOG_H

DIALOG_PLACES = [("Dialog", f"{DIALOG_W} × {DIALOG_H}", "In the middle of the screen, over the page; the page "
                                                         "behind it blurred, and nothing on it reacts."),
                 ("Title", f"{DIALOG_W - 2 * D_PAD} × {D_TITLE_H}", "What will be done: at most two lines at 32 px."),
                 ("What is lost", f"{DIALOG_W - 2 * D_PAD} × {D_DETAIL_H}", "What can't be got back: lines at 24 px."),
                 ("Cancel", f"{D_BUTTON_W} × {D_BUTTON_H}", "Leaves everything as it was."),
                 ("Confirm", f"{D_BUTTON_W} × {D_BUTTON_H}", "Red, the same size as Cancel: does it, for good.")]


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
                 ("Rail, while typing", f"{RAIL_W_} × {ACTION_H}", "What the content offers then: Keep, the "
                                                                   "main action, and Put back.")]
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
                                                  "the dash and Delete."),
             ("Cancel, OK", f"{KB_KEY_W * 2 + KB_GAP} × {KB_KEY_H}", "Cancel leaves the words as they were; OK keeps them."),
             ("Space", f"{KB_KEY_W * 6 + 5 * KB_GAP} × {KB_KEY_H}", "A space.")]


def page_with_field(actions=("Main action", "Action 2", "Action 3", "Action 4")):
    """A page whose content has one field, being typed into."""
    field = slot(FIELD_X, FIELD_Y, FIELD_W, FIELD_H, f"Field, being typed<br>{FIELD_W} × {FIELD_H}",
                 f"background:{CURRENT}")
    return frame_parts(content_words=False, actions=actions) + field


def in_place_screen():
    return screen(page_with_field(actions=("Keep", "Put back")))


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
            [("Cancel", 2), ("Space", 6), ("OK", 2)]]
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
LIST_W, LIST_ROW_H = 400, 96             # a list: rows the station's button height, 16 apart
LIST_ROW_W = LIST_W - 16 - SCROLL_W
DETAIL_X, DETAIL_W = CONTENT_X + LIST_W + 16, CONTENT_W - LIST_W - 16
VALUE_W, VALUE_H, LABEL_H = (DETAIL_W - 16) // 2, 96, 72
TABLE_HEAD_H, TABLE_ROW_H = 40, 48       # a table: a header that stays, rows of 48 that scroll under it
TABLE_ROWS = (BODY_H - TABLE_HEAD_H - 8) // TABLE_ROW_H
TABLE_ROW_W = CONTENT_W - 16 - SCROLL_W
assert TABLE_HEAD_H + 8 + TABLE_ROWS * TABLE_ROW_H == BODY_H

LIST_PLACES = [("List", f"{LIST_W} × {BODY_H}", "Rows that scroll in their own place, by ↑ ↓ or a finger; the title "
                                                "line and the rail stay where they are."),
               ("Row", f"{LIST_ROW_W} × {LIST_ROW_H}", "One thing: its name at 32 px, a second line at 24 px. A tap "
                                                       "opens it (the pale fill); the rail then holds what can be done "
                                                       "to it. No buttons on a row."),
               ("Scroll", f"{SCROLL_W} × {BODY_H}", "Where the rows stand; shown only when they don't all fit."),
               ("Detail", f"{DETAIL_W} × {BODY_H}", "The open row's labels and values."),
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
                   for i in range(5))
    rows += slot(CONTENT_X, BODY_Y + 5 * (LIST_ROW_H + 16), LIST_ROW_W, BODY_H - 5 * (LIST_ROW_H + 16), "",
                 "border-bottom:none;border-radius:22px 22px 0 0")
    bar = scroll_bar(CONTENT_X + LIST_W - SCROLL_W, BODY_Y, BODY_H, at=0.0, part=0.36)
    detail = slot(DETAIL_X, BODY_Y, DETAIL_W, LABEL_H, f"Label  ·  {DETAIL_W} × {LABEL_H}")
    vy = BODY_Y + LABEL_H + 16
    detail += "".join(slot(DETAIL_X + c * (VALUE_W + 16), vy + r * (VALUE_H + 16), VALUE_W, VALUE_H,
                           f"Value<br>{VALUE_W} × {VALUE_H}") for r in range(3) for c in range(2))
    body = rows + bar + detail
    return screen(frame_parts(actions=("Main action", "Action 2", "Action 3", "Action 4"), body=body))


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
    if kind == "practice":                   # a target
        return (f'<circle cx="12" cy="12" r="9.5" fill="none" stroke="{c}" stroke-width="2.4"></circle>'
                f'<circle cx="12" cy="12" r="5" fill="none" stroke="{c}" stroke-width="2.4"></circle>'
                f'<circle cx="12" cy="12" r="1.6" fill="{c}"></circle>')
    if kind == "dope":                       # a card of rows
        return (f'<rect x="3" y="2.5" width="18" height="19" rx="2.5" fill="none" stroke="{c}" stroke-width="2.4">'
                f'</rect><path d="M7 8 L17 8 M7 12 L17 12 M7 16 L13 16" stroke="{c}" stroke-width="2.4" '
                f'stroke-linecap="round"></path>')
    return kit.rail_icon(kind, c)


HOME_PLACES = [("match", "Match"), ("practice", "Practice"), ("dope", "Dope card"), ("weather", "Weather"),
          ("rifles", "Rifles"), ("settings", "Settings")]


def first_page(match=False):
    w, h = (CONTENT_W - 48) // 4, (BODY_H - 16) // 2
    shown = HOME_PLACES if match else HOME_PLACES[1:]
    tiles = "".join(card(CONTENT_X + (i % 4) * (w + 16), BODY_Y + (i // 4) * (h + 16), w, h,
                         f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;'
                         f'justify-content:center;gap:20px">{kit._svg(72, place_icon(kind))}'
                         f'<div style="font-size:{BODY}px;line-height:38px">{name}</div></div>')
                    for i, (kind, name) in enumerate(shown))
    acts = [("Load a match", "", not match)]
    return screen(rail_actions(acts) + status_lines() +
                  kit.page_title(CONTENT_X, CONTENT_Y, "Planning station", w=CONTENT_W) + tiles)


B0F_TITLE = "35.0 The first page"
def B0F():
    return (title(B0F_TITLE, "The root of the tree, in 35.18's frame: the places, and no Back. The station starts "
                                "here with no match loaded; with one, it starts on the match (35.1), and Back leads "
                                "here.") +
            row(col(1280, frame_label("NO MATCH LOADED: AS THE STATION STARTS"), first_page()), top=28) +
            row(col(1280, frame_label("A MATCH LOADED: BACK FROM THE MATCH"), first_page(match=True)), top=48))


# ---- 35.1 redrawn in 35.18's frame ---------------------------------------------------------------------------------------

def status_lines(links=("Rifle", "Kestrel"), live=("Kestrel",), battery=82):
    """The rail's status: each link by its icon, then the battery, one to a status line."""
    lines = [kit.link_line(n, "live" if n in live else "quiet") for n in links]
    lines.append(f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit._svg(26, kit.rail_icon("battery"))}'
                 f'<div style="width:14px"></div><div style="margin-left:4px;font-size:{CAP}px;line-height:28px">'
                 f'{battery}%</div></div>')
    n = len(lines)                          # seated at the rail's foot: the battery Status 1, the links above it
    return kit.status_veil(704 - n * STATUS_ROW) + "".join(
        box(RAIL_X + 4, 704 - (n - i) * STATUS_ROW + 2, RAIL_W_ - 4, 36, ln) for i, ln in enumerate(lines))


def rail_actions(acts):
    """The rail's actions, the first the main one: (words, second line, main)."""
    return "".join(kit.action(RAIL_X, 16 + i * (ACTION_H + 16), RAIL_W_, ACTION_H, w, sub) if main else
                   card(RAIL_X, 16 + i * (ACTION_H + 16), RAIL_W_, ACTION_H, centred(w, BODY, sub=sub))
                   for i, (w, sub, main) in enumerate(acts))


def title_of(words):
    return back(CONTENT_X, CONTENT_Y) + kit.page_title(TITLE_X, CONTENT_Y, words, w=TITLE_W)


FORTY_NAMES = ["Log", "Barricade", "Tank trap", "Ramp", "Rooftop", "Tyre", "Spool", "Rungs", "Prone", "Skills"]
FORTY_RANGES = [st[2] if all(st[2]) else [89, 114, 143] for st in kit.STAGES]      # every stage's targets ranged
FORTY = [(n, FORTY_NAMES[(n - 1) % 10], FORTY_RANGES[(n - 1) % 10] if n % 7 != 3 else [None, None, None],
          "sent" if n < 21 else "on" if n == 21 else "find" if n % 7 == 3 else "drops", f"{8 + n // 4:02d}:{n % 4 * 15:02d}")
         for n in range(1, 41)]


def match_framed(stages=kit.STAGES, name="Rimfire PRS, round two", first=0, nxt=("Next: stage 4", "Port holes"),
                 load_sub=""):
    """The match's stage cards, rows of five, the scroll's place kept; first is the first card in view."""
    far, step = kit.scale_end(max(r for st in stages for r in st[2] if r))
    cw, ch = (CONTENT_W - 16 - SCROLL_W - 4 * 16) // 5, (BODY_H - 16) // 2
    shown = stages[first:first + 10]
    grid = "".join(kit.stage_card(CONTENT_X + (i % 5) * (cw + 16), BODY_Y + (i // 5) * (ch + 16), cw, ch, st, far, step)
                   for i, st in enumerate(shown))
    rows = -(-len(stages) // 5)
    bar = (scroll_bar(CONTENT_X + CONTENT_W - SCROLL_W, BODY_Y, BODY_H, at=first // 5 / rows, part=2 / rows)
           if rows > 2 else "")
    acts = [(nxt[0], nxt[1], True), ("Load a match", load_sub, False)]
    return screen(rail_actions(acts) + status_lines() + title_of(name) + grid + bar)


B1_TITLE = "35.1 The match"
def B1():
    return (title(B1_TITLE, "In 35.18's frame: a card a stage, how far its targets are and where it stands; the "
                               "next stage to shoot is the main action.") +
            row(match_framed(), top=28) +
            row(col(1280, frame_label("FORTY STAGES: THE ROWS SCROLL, HERE AT STAGES 21 TO 30"),
                    match_framed(FORTY, "Extremes: a two-day match of forty stages", 20,
                                 ("Next: stage 22", "Barricade"))), top=48))


# ---- 35.2 redrawn in 35.18's frame ---------------------------------------------------------------------------------------

def rail_send(x, y, state="send", time="08:42", moved="0.2"):
    """The stage's step to the rifle, the rail's main action, in each of its states."""
    w = RAIL_W_
    if state == "wind":
        return card(x, y, w, 96, centred("Wind", BODY, kit.ON, "then Send", kit.ON_SOFT, CAP), kit.MAIN)
    if state == "send":
        return card(x, y, w, 96, centred("Send", BODY, kit.ON, "to the rifle", kit.ON_SOFT, CAP), kit.MAIN)
    if state == "waiting":
        return card(x, y, w, 96, centred("Waiting" + kit.WORKING, BODY, "#fff", "Pull on the rifle", CAPTION, CAP))
    if state == "on":
        return card(x, y, w, 96, centred(f"{kit.CHECK_INLINE} On the rifle", 28, "#fff", f"since {time}", CAPTION, CAP))
    if state == "again":
        return card(x, y, w, 96, centred("Send again", BODY, kit.ON, f"holds moved {moved}", kit.ON_SOFT, CAP), kit.MAIN)
    if state == "ranges":
        return card(x, y, w, 96, centred("Ranges", BODY, kit.ON, "then Send", kit.ON_SOFT, CAP), kit.MAIN)
    if state == "change":
        return card(x, y, w, 96, centred("Change", BODY, kit.ON, "to put it right", kit.ON_SOFT, CAP), kit.MAIN)
    if state == "rows":
        return card(x, y, w, 96, centred("How to shoot", BODY, kit.ON, "14 rows of 12", kit.ON_SOFT, CAP), kit.MAIN)
    return card(x, y, w, 96, centred("Try again", BODY, "#fff", "rifle not linked", CAPTION, CAP))


DOPE_COLS = [("Target", 260), ("Range", 180), ("Size, mil", 160), ("Drop, mil", 160), ("Wind, mil", 240)]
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
                 extra="", table=True, timer=False):
    """The stage's page: the step to the rifle the main action, then what else the stage offers; the dope's table.
    Once the stage is on the rifle, the plan is made: the run takes How to shoot's place, the squad's timing with a
    timer paired, the shooter's calls without one (with a timer, the calls are each run's hits)."""
    sent = state in ("on", "again")
    run = (("Time", "the squad") if timer else ("The calls", "after the run")) if sent else ("How to shoot", "no plan yet")
    others = [run, ("Targets", "range, aim"), ("Change", "the stage")]
    others = [o for o in others if not (state == "change" and o[0] == "Change")]
    acts = "".join(card(RAIL_X, 16 + (i + 1) * 112, RAIL_W_, 96, centred(w, BODY, sub=sub, sub_colour=CAPTION))
                   for i, (w, sub) in enumerate(others))
    focus = box(RAIL_X, 16, RAIL_W_, 96, "", RING) if ring else ""
    return screen(rail_send(RAIL_X, 16, state) + focus + acts +
                  status_lines3(rifle=rifle, battery=battery, extra=(("Timer", "quiet"),) if timer else ()) +
                  title_of(fit(name, BODY, TITLE_W - 24)) + (dope_table(targets) if table else "") + extra)


def send_states():
    """The main action in each of its states, at the rail's size."""
    cells = [("ranges", "A range missing"), ("wind", "No wind at all yet"), ("send", "Whole, not on the rifle"),
             ("waiting", "Sent: taken on Pull"), ("on", "On the rifle"), ("again", "On the rifle, wind moved"),
             ("change", "Can't be planned"), ("rows", "More rows than the rifle's card"),
             ("nolink", "The rifle's link down")]
    out = ""
    for i, (st, cap) in enumerate(cells):
        x, y = (i % 3) * 256, (i // 3) * 148
        out += (f'<div style="position:absolute;left:{x}px;top:{y}px;width:240px;font:600 14px Inter,sans-serif;'
                f'color:#55555a">{cap}</div>')
        out += (f'<div style="position:absolute;left:{x}px;top:{y + 24}px">' +
                kit.themed(f'<div style="position:relative;width:224px;height:112px;background:#000;border-radius:6px">'
                           f'{rail_send(8, 8, st)}</div>') + '</div>')
    return f'<div style="position:relative;width:1280px;height:432px">{out}</div>'


B2_TITLE = "35.2 A stage"
def B2():
    return (title(B2_TITLE, "In 35.18's frame: the stage's dope in a table, the step to the rifle the main "
                               "action; How to shoot until it is sent, then the run: the squad's timing or the calls.") +
            row(stage_framed(), top=28) +
            row(col(1280, frame_label("ON THE RIFLE, A TIMER PAIRED: THE SQUAD'S TIMING TAKES HOW TO SHOOT'S PLACE"),
                    stage_framed("on", timer=True)), top=48) +
            row(col(1280, frame_label("ON THE RIFLE, NO TIMER: THE SHOOTER'S CALLS TAKE IT"), stage_framed("on")),
                top=48) +
            row(col(1280, frame_label("THE MAIN ACTION, IN EACH OF ITS STATES"), send_states()), top=40))


# ---- 35.3 redrawn in 35.18's frame ---------------------------------------------------------------------------------------

DX, DW = CONTENT_X + LIST_W + 16, CONTENT_W - LIST_W - 16      # the detail beside the list
HALF = (DW - 16) // 2
KEYS_ICON = ('<rect x="1.5" y="5" width="21" height="14" rx="2.5" fill="none" stroke="{c}" stroke-width="2.2"></rect>'
             '<path d="M5 9 L7 9 M10 9 L12 9 M15 9 L17 9 M7 15 L17 15" stroke="{c}" stroke-width="2.2" '
             'stroke-linecap="round"></path>')


def status_lines3(rifle="quiet", keys=None, extra=(), battery=82):
    """The rail's status, from the foot: the battery, the Kestrel, the rifle, and the keyboard when it stops answering."""
    lines = []
    if keys:
        c = CAPTION
        icon = KEYS_ICON.format(c=c) + f'<path d="M3 3 L21 21" stroke="{c}" stroke-width="2.6" stroke-linecap="round"></path>'
        lines.append(f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit._svg(26, icon)}'
                     f'<div style="width:14px"></div><div style="margin-left:4px;font-size:{CAP}px;line-height:28px;'
                     f'color:{CAPTION}">Keyboard</div></div>')
    for n, st in extra:
        if n == "Wi-Fi":                     # its own icon: the network's arcs, orange when it is on
            c = ORANGE
            icon = (f'<path d="M2 9 Q12 0 22 9 M5.5 12.5 Q12 6.5 18.5 12.5 M9 16 Q12 13 15 16" fill="none" '
                    f'stroke="{c}" stroke-width="2.4" stroke-linecap="round"></path><circle cx="12" cy="19.5" r="2" '
                    f'fill="{c}"></circle>')
            lines.append(f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit._svg(26, icon)}'
                         f'<div style="width:14px"></div><div style="margin-left:4px;font-size:{CAP}px;'
                         f'line-height:28px">{n}</div></div>')
        else:
            lines.append(kit.link_line(n, st))
    lines += [kit.link_line("Rifle", rifle), kit.link_line("Kestrel", "live"),
              f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit._svg(26, kit.rail_icon("battery"))}'
              f'<div style="width:14px"></div><div style="margin-left:4px;font-size:{CAP}px;line-height:28px">'
              f'{tag(f"{battery}%", CAP, pad=8) if battery <= 15 else f"{battery}%"}</div></div>']
    n = len(lines)
    return kit.status_veil(704 - n * STATUS_ROW) + "".join(
        box(RAIL_X + 4, 704 - (n - i) * STATUS_ROW + 2, RAIL_W_ - 4, 36, ln) for i, ln in enumerate(lines))


def target_line(i, t, open_=False, typing=None):
    """A target in the list: its name, its range and direction, how the direction was found and the wind's clock."""
    tid, r, brg, how, _ = t
    rng = f"{typing}{kit.CURSOR} m" if typing is not None else f"{r} m" if r else tag("Range?", CAP)
    where = f" • {brg}°" if brg is not None else ""
    clock_ = kit.unit_clock(kit.WIND[2] - (brg if brg is not None else kit.REF))
    second = f"{how or 'not aimed'} • Wind {clock_}" if r else (how or "not aimed")
    inner = (f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;gap:16px;box-sizing:border-box">'
             f'<div style="font-size:{VALUE}px;line-height:40px;width:56px">{tid}</div>'
             f'<div style="flex:1;min-width:0">{stacked([(rng + where, BODY, "#fff"), (second, CAP, CAPTION)], pad=0)}'
             f'</div></div>')
    return card(CONTENT_X, BODY_Y + i * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H, inner, CURRENT if open_ else kit.GREY)


def targets_list(open_=1, typing="135"):
    rows = "".join(target_line(i, t, i == open_, typing if i == open_ else None) for i, t in enumerate(kit.KYL))
    wind = stacked([(f"Wind {kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s", BODY, "#fff"), (f"from {kit.WIND[2]}°", CAP, CAPTION)])
    rows += card(CONTENT_X, BODY_Y + 4 * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H, wind,
                 CURRENT if open_ == 4 else kit.GREY)
    return rows


def value_box(x, y, w, name, value, h=96):
    return box(x, y, w, h, stacked([(name, CAP, CAPTION), (value, VALUE, "#fff")]), kit.INFO_RING)


def target_detail(t=kit.KYL[1]):
    """The open target: its direction, its holds, and the stage from above."""
    tid, r, brg, how, _ = t
    e, wh = kit.target_holds(r, brg)
    return (kit.field_row(DX, BODY_Y, HALF, 96, "Direction", f"{brg}°", sub=how) +
            value_box(DX + HALF + 16, BODY_Y, HALF, "Holds, mil", f"{e}&nbsp;&nbsp;{wh}") +
            kit.panel(DX, BODY_Y + 112, DW, BODY_H - 112, kit.from_above))


def targets_framed(keys=True):
    acts = [("Next", "then T3", True), ("Aim", "T2", False), ("North", kit.NORTH_WORDS, False)]
    body = targets_list() + target_detail()
    if not keys:                             # the numpad over the detail, the open row's range beside it
        px = CONTENT_X + CONTENT_W - PAD_W
        body += overlay(px, PAD_Y, PAD_W, PAD_H) + \
            box(px + 16, PAD_Y + 16, PAD_W - 32, PAD_HEAD, stacked([("T2 • Range", CAP, CAPTION),
                                                                   (f"135{kit.CURSOR} m", VALUE, "#fff")]),
                f"background:{CURRENT};border-radius:22px")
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
    return screen(rail_actions(acts) + status_lines3(keys=not keys) + title_of("Targets • Stage 9") + body)


def wind_framed():
    """The Wind row open: the wind's values in the detail, the clock at T1 the control under them."""
    acts = [("Read", "the Kestrel", False), ("Aim", "into the wind", False), ("North", kit.NORTH_WORDS, False)]
    # where the wind is from is said once: the ring, its bearing and its clock at T1 in the ring's corner
    detail = (kit.field_row(DX, BODY_Y, HALF, 96, "Wind", "2.0 m/s") +
              kit.field_row(DX + HALF + 16, BODY_Y, HALF, 96, "Gust", "3.5 m/s") +
              kit.panel(DX, BODY_Y + 112, DW, BODY_H - 112, kit.wind_ring) +
              box(DX + 20, BODY_Y + 128, 150, 96, stacked([("290°", VALUE, "#fff"), ("2:00 at T1", CAP, CAPTION)],
                                                          pad=0)))
    return screen(rail_actions(acts) + status_lines3() + title_of("Targets • Stage 9") + targets_list(open_=4) + detail)


def aim_framed(north=True):
    """Aiming at a target, the station upright, its back to it: the live direction and inclination, the needle."""
    big = "256°" if north else "24° right of T1"
    vals = value_box(CONTENT_X, BODY_Y, 296, "Direction", big) + value_box(CONTENT_X, BODY_Y + 112, 296, "Inclination",
                                                                         "2° up")
    shown = kit.KYL if north else [t for t in kit.KYL if t[3] == "aimed"]
    pic = kit.panel(CONTENT_X + 312, BODY_Y, CONTENT_W - 312, BODY_H,
                    lambda w, h: kit.from_above(w, h, shown, needle=("T3", 160, 256), north=north))
    return screen(rail_actions([("Set", "T3, 160 m", True)]) + status_lines3() + title_of("Aim at T3") + vals + pic)


def north_framed():
    """North, the station having no compass: from the rifle, lined up beside it, or a bearing for the way it points."""
    picks = choice(CONTENT_X, BODY_Y, 208, 96, "Rifle", picked=True) + choice(CONTENT_X + 224, BODY_Y, 208, 96, "Bearing")
    pic = kit.panel(CONTENT_X + 448, BODY_Y, CONTENT_W - 448, BODY_H, kit.from_above)
    return screen(rail_actions([("Set", "lined up", True)]) + status_lines3() + title_of("North") + picks + pic)


B3_TITLE = "35.3 The stage's targets"
def B3():
    return (title(B3_TITLE, "In 35.18's frame: the targets a list, the open one's direction, holds and the stage "
                               "from above beside it; the wind the list's last row; aiming and north pages of their own.") +
            row(col(1280, frame_label("THE TARGETS, A RANGE TYPED IN THE OPEN ROW"), targets_framed()), top=28) +
            row(col(1280, frame_label("THE WIND ROW OPEN"), wind_framed()), top=48) +
            row(col(1280, frame_label("AIMING"), aim_framed()), top=48) +
            row(col(1280, frame_label("NORTH"), north_framed()), top=48) +
            row(col(1280, frame_label("BEFORE NORTH IS SET"), aim_framed(north=False)), top=48) +
            row(col(1280, frame_label("A RANGE TOUCHED, OR NO KEYBOARD: THE NUMPAD OVER THE DETAIL"),
                    targets_framed(keys=False)), top=48))


# ---- 35.4 to 35.7 redrawn in 35.18's frame ------------------------------------------------------------------------------

THIRD = (CONTENT_W - 32) // 3


def weather_framed(meter=False):
    """The weather's source and values, then the wind: its dial, the wind in use, its speed, the window it is taken over."""
    readings = kit.RECORD if meter else kit.KESTREL_READINGS
    hw = (CONTENT_W - 432 - 32) // 2
    top = (choice(CONTENT_X, BODY_Y, 208, 96, "Kestrel", True) + choice(CONTENT_X + 224, BODY_Y, 208, 96, "By hand") +
           value_box(CONTENT_X + 448, BODY_Y, hw, "Temperature", "9.0 °C") +
           value_box(CONTENT_X + 448 + hw + 16, BODY_Y, hw, "Pressure", "1004.6 hPa"))
    y2 = BODY_Y + 112
    vals = "".join(value_box(CONTENT_X + i * (THIRD + 16), y2, THIRD, n, v) for i, (n, v) in
                   enumerate([("Humidity", "78 %"), ("Latitude • by hand", "45.0° S"), ("Density altitude", "-120 m")]))
    y3, ds = y2 + 112, BODY_H - 224
    dial = kit.panel(CONTENT_X, y3, ds, ds, lambda w, h: kit.wind_dial(w, readings))
    rx, rw = CONTENT_X + ds + 16, CONTENT_W - ds - 16
    count = "120 readings" if meter else "3 readings"
    in_use = value_box(rx, y3, rw, f"Wind in use • {count}", f"{kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s from {kit.WIND[2]}°")
    sh = ds - 224
    strip = box(rx, y3 + 112, rw, sh, kit.speed_strip(rw, sh, readings, joined=meter), kit.INFO_RING)
    sw = (rw - 32) // 3
    spans = "".join(choice(rx + i * (sw + 16), y3 + ds - 96, sw, 96, f"{m} min", m == 2) for i, m in enumerate((2, 5, 10)))
    extra = (("Wind meter", "live"),) if meter else ()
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
    acts = [("Use this rifle", "", True), ("Add a rifle", "", False), ("Remove", "this rifle", False),
            ("Removed", "2 rifles", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Rifles") + find + rows + detail)


# Where a rifle comes from: a Kestrel, as on the unit (ADR-027 steps 5 and 6, its words), never typed (the owner,
# 2026-12-21). The station reads a Kestrel as a phone does, and plays a Kestrel 5700 for the Kestrel LiNK app.
def add_rifle_framed():
    rows = list_rows_([("Kestrel 5700", "With the phone app closed", "", False, ""),
                       ("Kestrel LiNK", "Sent from the phone", "", False, "")])
    return screen(status_lines3() + title_of("Add a rifle") + rows)


# The Kestrel's guns in its order as they arrive (about 3 s each), the one selected on it ticked at once; a gun with a
# kept rifle's name replaces it, the kept one going to Removed.
KESTREL_GUNS = [("6.5cm-147-24", "838 m/s • zero 100 m", True, True, "kept"),
                ("22-lapua-mm", "327 m/s • zero 50 m", True, False, ""),
                ("308-175-20", "830 m/s • zero 100 m", False, False, "kept"),
                ("243-105-24", "905 m/s • zero 100 m", False, False, "")]

def kestrel_read_framed():
    rows = list_rows_([(n, sub, TICK if ticked else "&nbsp;", open_, "") for n, sub, ticked, open_, _ in KESTREL_GUNS])
    reading = card(CONTENT_X, BODY_Y + len(KESTREL_GUNS) * (LIST_ROW_H + 16), LIST_ROW_W, LIST_ROW_H,
                   stacked([("Reading the guns…", BODY, ORANGE), ("4 read", CAP, CAPTION)], pad=16), tap=False)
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
                     ("Waiting for the phone…", BODY, ORANGE)], pad=0, align="center", gap=16)
    return screen(rail_actions([("Stop", "", False)]) + status_lines3() + title_of("Kestrel LiNK") +
                  box(CONTENT_X, BODY_Y, CONTENT_W, BODY_H - 96, words))


def rifles_none_framed():
    """What is typed matches no rifle: the list says so in its place, and Show all clears what is typed."""
    n = len(kit.RIFLES)
    find = kit.find_box(CONTENT_X, BODY_Y, LIST_ROW_W, "6.8", "none")
    none = label(CONTENT_X + 20, BODY_Y + 112, LIST_ROW_W - 20, "No rifle matches “6.8”", sub=f"{n} rifles in all")
    acts = [("Show all", f"{n} rifles", True), ("Add a rifle", "", False), ("Removed", "2 rifles", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Rifles") + find + none)


def removed_framed():
    rows = list_rows([(n, l, False, i == 0) for i, (n, l) in enumerate(kit.REMOVED)])
    detail = label(DX, BODY_Y, DW, "6.5cm-140-26 old barrel", sub="removed 30 Nov")
    vals = [("Velocity", "861 m/s"), ("Zero", "100 m"), ("Twist", "1:8 in, right"), ("Bullet", "140 gr • 0.264 in")]
    detail += "".join(value_box(DX + (i % 2) * (HALF + 16), BODY_Y + 88 + (i // 2) * 112, HALF, *v)
                      for i, v in enumerate(vals))
    acts = [("Put back", "", True), ("Remove", "for good…", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Removed rifles") + rows + detail)


def load_framed():
    rows = list_rows([("Rimfire PRS, round two", "10 stages", True, True), ("Centre-fire match", "15 stages", False, False),
                      ("Club day", "4 stages", False, False)])
    checks = [(False, "Ranges for 33 of 37 targets", "stage 9 gives none"), (True, "Every course of fire", "but stage 8's last position"),
              (False, "Plate sizes for 14 of 37", "the others have no size"), (True, "Times and round counts", "120 s each, 106 rounds")]
    detail = label(DX, BODY_Y, DW, "Rimfire PRS, round two", sub="10 stages • 37 targets")
    for i, (ok, w, d) in enumerate(checks):
        detail += label(DX, BODY_Y + 88 + i * 88, DW, w if ok else tag(w, CAP), CAP if not ok else BODY, d)
    return screen(rail_actions([("Use this match", "", True)]) + status_lines3(extra=(("Wi-Fi", "quiet"),)) +
                  title_of("Load a match") + rows + detail)


def change_framed():
    tw = (CONTENT_W - 64) // 5
    cap = lambda y, words: box(CONTENT_X, y, 600, 32, f'<div style="font-size:{CAP}px;color:{CAPTION}">{words}</div>')
    tgts = ""
    for i, (tid, r, _) in enumerate(kit.PORT):
        pulled = tid == "T5"
        words = stacked([(f"<s>{tid}</s>" if pulled else tid, VALUE, CAPTION if pulled else "#fff"),
                         ("pulled" if pulled else f"{r} m", CAP, CAPTION)], pad=16)
        tgts += card(CONTENT_X + i * (tw + 16), BODY_Y + 32, tw, 96, words)
    chips = [("Position 1", "T1", 2, None), ("Position 2", "T2", 2, None), ("Position 3", "T3", 2, None),
             ("Position 4", "T4", 2, None), ("Position 5", "T4", 2, "T5")]
    y2 = BODY_Y + 32 + 96 + 16 + 32
    seq = "".join(kit.change_chip(CONTENT_X + i * (tw + 16), y2, tw, 96, *c, picked=i == 4) for i, c in enumerate(chips))
    y3 = y2 + 96 + 16 + 32
    bar = "".join(choice(CONTENT_X + i * 112, y3, 96, 96, t, picked=t == "T4") for i, t in enumerate(["T1", "T2", "T3", "T4"]))
    sx = CONTENT_X + 4 * 112 + 32
    bar += (card(sx, y3, 96, 96, centred("−", 40)) + box(sx + 96, y3, 88, 96, centred("2", 40)) +
            card(sx + 184, y3, 96, 96, centred("+", 40)))
    y4 = y3 + 96 + 16
    rw = (CONTENT_W - 48) // 4
    why = "".join(choice(CONTENT_X + i * (rw + 16), y4, rw, 96, r, picked=i == 0, size=CAP) for i, r in enumerate(kit.REASONS))
    body = (cap(BODY_Y, "Targets") + tgts + cap(y2 - 32, "Shot order") + seq + cap(y3 - 32, "Position 5") + bar + why)
    acts = [("Done", "", True), ("Add a shot", "after 5", False), ("As printed", "", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Changing stage 4") + body)


def changed_framed():
    return screen(rail_send(RAIL_X, 16, "again").replace("holds moved 0.2", "the change") +
                  card(RAIL_X, 128, RAIL_W_, 96, centred("How to shoot", BODY, sub="no plan yet", sub_colour=CAPTION)) +
                  card(RAIL_X, 240, RAIL_W_, 96, centred("Targets", BODY, sub="range, aim", sub_colour=CAPTION)) +
                  card(RAIL_X, 352, RAIL_W_, 96, centred("Change", BODY, sub="the stage", sub_colour=CAPTION)) +
                  status_lines3() + title_of("Stage 4 • Port holes") + dope_table(kit.PORT, pulled=("T5",)))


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
            row(col(1280, frame_label("REMOVED RIFLES"), removed_framed()), top=48))


B6_TITLE = "35.6 Loading a match"
def B6():
    return (title(B6_TITLE, "In 35.18's frame: the matches on the card a list, the open one's checks beside it.") +
            row(load_framed(), top=28))


B7_TITLE = "35.7 Changing a stage at the match"
def B7():
    return (title(B7_TITLE, "In 35.18's frame: a target pulled, its shots moved, why; then the stage, Send again.") +
            row(col(1280, frame_label("CHANGING IT"), change_framed()), top=28) +
            row(col(1280, frame_label("AFTER THE CHANGE"), changed_framed()), top=48))


# ---- 35.8 to 35.11 redrawn in 35.18's frame -----------------------------------------------------------------------------

KEY_PARTS = [("Enter", "the rail's first", "The main action; in a field, keeps the value and goes to the next."),
             ("Esc", "the title line", "Back; in a field, puts the value back; in a dialog, Cancel."),
             ("Tab", "rail, content", "From the rail to the content and back."),
             ("↑ ↓ ← →", "the content", "Rows, cards and choices; ← → step a choice, or the wind's clock."),
             ("0–9 − . +", "a field", "Type into the open field, where it stands; − and + step a stepper. A key "
                                      "closes the numpad a touch opened."),
             ("a–z", "a list", "Find in the list."),
             ("M W R S", "anywhere", "The match, Weather, Rifles, Settings: the first page's places.")]

B8_TITLE = "35.8 The keys"
def B8():
    return (title(B8_TITLE, "The keyboard, its keys by what they do in 35.18's frame; while keys are pressed, the "
                               "ring shows where they act. A field reached by the keys is typed in place; one touched "
                               "opens the screen's numpad.") +
            row(col(1290, kit.keyboard_drawing()), top=28) +
            row(col(1280, frame_label("WHILE KEYS ARE PRESSED: THE RING ON THE MAIN ACTION"), stage_framed(ring=True)),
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
        acts = []
    else:
        detail = label(DX, BODY_Y, DW, fit(name, BODY, DW), sub=sub)
        for i, (ok, w, d) in enumerate(checks[:5]):
            detail += label(DX, BODY_Y + 88 + i * 88, DW, w if ok else tag(fit(w, CAP, DW - 32), CAP),
                            CAP if not ok else BODY, fit(d, CAP, DW))
        acts = [("Use this match", "", True)]
    return screen(rail_actions(acts) + status_lines3(extra=(("Wi-Fi", "quiet"),)) + title_of("Load a match") +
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
                           (f"Next: stage {nxt['number']}", fit(nxt.get("name", ""), CAP, 180)),
                           load_sub=f"{len(cbad)} to check")),
             ("Its checks, on Load a match", load_page("badly_written.json", f"{len(bad['stages'])} stages", cbad)),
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


def plan_framed(way="once"):
    ways = list_rows([(label_, kit.way_facts(key), key == way, key == way) for label_, key in kit.WAYS])
    steps = kit.plan_steps(way)
    first = next((d for _, _, d, _ in steps if d is not None), None)
    before = value_box(CONTENT_X, BODY_Y + 3 * 112, LIST_ROW_W, "Before the start",
                       f"Dial {first:.1f}" if first is not None else "Turret at zero")
    cols, out, rows_on = [64, 208, 120, DW - 392], "", {}
    for i, (tid, r, dial, hold) in enumerate(steps):
        y = BODY_Y + i * 112
        e, w_, _ = kit.holds_text(r)
        letter = rows_on.setdefault((hold, w_), chr(ord("A") + len(rows_on)))
        turret = f"Dial {dial:.1f}" if dial is not None else f'<span style="color:{CAPTION}">stays</span>'
        cells = [stacked([(letter, VALUE, "#fff")], pad=16),
                 stacked([(f"{tid} ×2 • {r} m", BODY, "#fff"), (f"dope {e} • {w_}", CAP, CAPTION)], pad=8, gap=0),
                 stacked([(turret, BODY, "#fff")], pad=8),
                 stacked([(f"{kit.hold_words(hold)} • {w_}", VALUE, "#fff" if hold else CAPTION)], pad=8)]
        xs = [DX + sum(cols[:k]) for k in range(4)]
        out += box(DX, y, DW, 96, "", kit.INFO_RING) + "".join(box(xs[k], y, cols[k], 96, c) for k, c in enumerate(cells))
    return screen(rail_actions([("Done", "", True)]) + status_lines3() + title_of("How to shoot stage 3") +
                  ways + before + out)


B10_TITLE = "35.10 How to shoot: the shooter's plan, on the dope"
def B10():
    return (title(B10_TITLE, "In 35.18's frame: the three ways a list, the one picked open and ticked; each shot "
                                "beside it, its dial or its hold.") + row(plan_framed(), top=28))


def looks_row():
    w = RAIL_W_
    looks = [("The ring", "the keys' place, only while keys are pressed",
              card(8, 8, w, 96, centred("Targets", BODY)) + box(8, 8, w, 96, "", RING)),
             ("The pale fill", "the open row: where you are", card(8, 8, 300, 96, centred("T2  135 m", BODY), CURRENT)),
             ("A tick", "chosen, in use, on: a shape, not a colour", choice(8, 8, w, 96, "2 min", True)),
             ("Solid orange", "the page's main action, the rail's first", kit.action(8, 8, w, 96, "Send", "to the rifle")),
             ("A yellow tag", "look here: something is missing or moved",
              box(8, 8, 300, 96, centred(tag("Range?", BODY), BODY))),
             ("Red", "Confirm, for what can't be undone", card(8, 8, w, 96, centred("Confirm", BODY, kit.ON), kit.DANGER)),
             ("Running dots", "work under way, never a fill", rail_send(8, 8, "waiting")),
             ("A link's icon", "grey, slashed: off; orange: on; green, waves: messages flowing",
              box(20, 2, 280, 108, kit.link_line("Rifle", "off") + kit.link_line("Rifle", "quiet") +
                  kit.link_line("Kestrel", "live")))]
    return '<div style="display:flex;flex-wrap:wrap;gap:20px 18px">' + "".join(kit._swatch(*l) for l in looks) + "</div>"


def motion_framed():
    dots = lambda k: (' <span style="letter-spacing:2px">' + "".join(
        f'<span style="opacity:{1 if i == k else 0.25}">•</span>' for i in range(3)) + "</span>")
    w = RAIL_W_
    wait = [(f"{t} ms", card(8, 8, w, 96, centred("Waiting" + dots(k), BODY, "#fff", "Pull on the rifle", CAPTION, CAP)))
            for k, t in enumerate((0, 400, 800))]
    tick = lambda o: kit.CHECK.replace("<svg", f'<svg style="display:inline;vertical-align:-3px;opacity:{o}"')
    landed = [(t, card(8, 8, w, 96, centred(f"{tick(o)} On the rifle", BODY, "#fff", "since 08:42", CAPTION, CAP)))
              for t, o in (("Pull: 0 ms", 0), ("120 ms", 0.6), ("200 ms", 1))]
    cell = lambda a: box(8, 32, 300, 48, f'<div style="position:absolute;inset:0;background:{CURRENT};opacity:{a}"></div>'
                                         f'<div style="position:relative;height:100%;display:flex;align-items:center;'
                                         f'padding-left:16px;font-size:{VALUE}px">1.4&nbsp;&nbsp;R0.7</div>')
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
        out += scroll_bar(CONTENT_X + LIST_W - SCROLL_W, BODY_Y, BODY_H, *scrolled)
    return out


TICK = kit.CHECK
SETTINGS_ROWS = [("Links", "rifle, Kestrel, timer"), ("Wi-Fi", "for match files"),
                 ("Screen", "light • 80%"), ("This station", "name, time, version"),
                 ("The card", "12.4 GB free")]


def settings_framed(open_, detail, acts=(), rows=SETTINGS_ROWS, scrolled=None):
    lst = list_rows_([(w, s, "", w == open_, "") for w, s in rows[:5]], scrolled=scrolled)
    return screen(rail_actions(acts) + status_lines3(extra=(("Wi-Fi", "quiet"),)) + title_of("Settings") + lst + detail)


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


def practice_framed():
    rows = [("T1  100 m", "0.9  R0.4", "", False, ""), (f"T2  15{kit.CURSOR} m", "", "", True, ""),
            ("Wind", "2.0 / 3.5 m/s from 3:00", "", False, "")]
    detail = (value_box(DX, BODY_Y, DW, "Holds, mil • at 150 m", "2.2&nbsp;&nbsp;R0.7") +
              kit.field_row(DX, BODY_Y + 112, DW, 96, "Size", "100 mm"))
    acts = card(RAIL_X, 128, RAIL_W_, 96, centred("Add", BODY, sub="a target", sub_colour=CAPTION))
    return screen(rail_send(RAIL_X, 16, "send") + acts + status_lines3() + title_of("Practice") + list_rows_(rows) +
                  detail)


def dope_card_framed():
    fw = (CONTENT_W - 48) // 4
    fields = "".join(kit.field_row(CONTENT_X + i * (fw + 16), BODY_Y, fw, 96, c, v, current=i == 2)
                     for i, (c, v) in enumerate([("From", "50 m"), ("To", "300 m"), ("Step", "25 m"), ("Wind", "2 m/s")]))
    winds = (1, 2, 3, 4)
    cols = [("Range", 200), ("Drop, mil", 200)] + [(f"{v} m/s", (CONTENT_W - 32 - 400) // 4) for v in winds]
    rows = [[(f"{r} m", BODY, "#fff"), (f"{kit.elev(r):.1f}", VALUE, "#fff")] +
            [(f"{kit.wind_hold(r, v):.1f}", BODY, "#fff") for v in winds] for r in range(50, 301, 25)]
    visible = (BODY_H - 112 - TABLE_HEAD_H - 8) // TABLE_ROW_H
    rail_ = (kit.action(RAIL_X, 16, RAIL_W_, 96, "Send", "11 rows of 12") +
             card(RAIL_X, 128, RAIL_W_, 96, centred("Save", BODY, sub="to print", sub_colour=CAPTION)))
    return screen(rail_ + status_lines3() + title_of(f"Dope card • {kit.RIFLE}") + fields +
                  table_at(CONTENT_X, BODY_Y + 112, cols, rows, visible))


B13_TITLE = "35.13 Practice and the dope card"
def B13():
    return (proposal(B13_TITLE, "In 35.18's frame: practice a stage typed by hand, sent as a stage is; the dope card "
                                "its range and step above a table that scrolls. The first page without a match is 35.0.") +
            row(col(1280, frame_label("PRACTICE: A STAGE MADE BY HAND"), practice_framed()), top=28) +
            row(col(1280, frame_label("THE DOPE CARD"), dope_card_framed()), top=48))


def route_rows(route, open_=None):
    rl = reloads(route)
    return [(PLACES[n], (f'{tag("Reload first", CAP, pad=8)} • ' if rl.get(n) else "  ".join(ts) + " • ") +
             f"{sum(shots(t) for t in ts)} rounds", disc(n), n == open_, "") for n, _, ts in route]


def bay_panel(route=ROUTE, here=None):
    return kit.panel(DX, BODY_Y, DW, BODY_H, lambda w, h: bay(w, h, route, here))


def ipsc_framed():
    acts = [("Walk it", "step by step", True), ("Plans", "A of 2", False)]
    total = sum(shots(t) for _, _, ts in ROUTE for t in ts)
    sums = label(CONTENT_X, BODY_Y + 4 * 112, LIST_ROW_W, f"{total} rounds • 1 reload", CAP, "about 16.2 s")
    return screen(rail_actions(acts) + status_lines3() + title_of("Stage 2 • Medium course") +
                  list_rows_(route_rows(ROUTE)) + sums + bay_panel())


def plans_framed():
    rows = [(f"{k}  {n}", f"1 reload • {t.replace('about ', '')}", TICK if k == "A" else "", k == "B", "")
            for k, n, _, t, _ in PLANS]
    acts = [("Use plan B", "", True), ("Make my own", "from B", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Plans • Stage 2") + list_rows_(rows) +
                  bay_panel(ROUTE_B))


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
                  box(CONTENT_X, BODY_Y, LIST_W, BODY_H, big) + bay_panel(here=n))


B14_TITLE = "35.14 An IPSC stage: the plan, with the agent's help"
def B14():
    return (proposal(B14_TITLE, "In 35.18's frame: the stage's places a list beside its drawing; the agent's plans, "
                                "one picked; the walk a place at a time.") +
            row(ipsc_framed(), top=28) +
            row(col(1280, frame_label("THE AGENT'S PLANS"), plans_framed()), top=48) +
            row(col(1280, frame_label("WALK IT: A PLACE AT A TIME"), walk_framed()), top=48))


def squad_framed():
    rows = [(n, line, disc(i + 1), n == "Alex", "") for i, (n, line, _) in enumerate(SQUAD)]
    detail = (value_box(DX, BODY_Y, HALF, "Time", "88.15 s") + value_box(DX + HALF + 16, BODY_Y, HALF, "Hits", "7 of 10") +
              box(DX, BODY_Y + 112, DW, 200, shot_strip(DW, 200, ALEX), kit.INFO_RING))
    acts = [("Next: Sam", "then start the timer", True), ("Its hits", "7 of 10", False), ("Time again", "asks first", False)]
    return screen(rail_actions(acts) + status_lines3(extra=(("Timer", "quiet"),)) + title_of("Squad • Stage 4") +
                  list_rows_(rows) + detail)


def running_framed():
    shown = [t for t in ALEX if t <= 47.5]
    big = box(CONTENT_X, BODY_Y, CONTENT_W, 280, stacked([(f"shot {len(shown)}", BODY, CAPTION),
                                                          ("47.5 s", 120, "#fff")], align="center", pad=0))
    strip = box(CONTENT_X, BODY_Y + 296, CONTENT_W, 200, shot_strip(CONTENT_W, 200, shown), kit.INFO_RING)
    return screen(status_lines3(extra=(("Timer", "live"),)) + title_of("Sam • Stage 4") + big + strip)


def score_framed():
    sw = 2 * STEP_KEY + 32 + 240
    zones = "".join(stepper(CONTENT_X + (i // 3) * (sw + 48), BODY_Y + (i % 3) * 112,
                            f'<span style="font-size:{BODY}px">{z}</span>&nbsp;&nbsp;{n}')
                    for i, (z, n) in enumerate(ZONES))
    vw = (CONTENT_W - 48) // 4
    vals = "".join(value_box(CONTENT_X + i * (vw + 16), BODY_Y + 352, vw, c, v) for i, (c, v) in
                   enumerate([("Points", "95"), ("Time", "16.82 s"), ("Hit factor", "5.6480"), ("Hits", "24 of 24")]))
    return screen(rail_actions([("Keep", "next is Jo", True)]) + status_lines3(extra=(("Timer", "quiet"),)) +
                  title_of("Sam • Stage 2") + zones + vals)


B15_TITLE = "35.15 The timer and the squad"
def B15():
    return (proposal(B15_TITLE, "In 35.18's frame: the squad a list beside the open shooter's run; the run as the "
                                "timer hears it; an IPSC run scored with steppers.") +
            row(squad_framed(), top=28) +
            row(col(1280, frame_label("A RUN: THE TIMER TIMES, THE STATION LISTENS"), running_framed()), top=48) +
            row(col(1280, frame_label("AN IPSC RUN SCORED"), score_framed()), top=48))


def calls_framed():
    rows = [(f"{t}  {r} m", call + (f" {by}" if by else ""), "", t == "T3", "") for t, r, call, by in CALLS]
    cw_ = (DW - 32) // 3
    detail = ("".join(choice(DX + i * (cw_ + 16), BODY_Y, cw_, 96, c, c == "Low") for i, c in
                      enumerate(("Hit", "Low", "High"))) +
              kit.field_row(DX, BODY_Y + 112, DW, 96, "By", "0.1 mil", current=True, typing=True))
    return screen(rail_actions([("Keep", "then the next stage", True)]) + status_lines3() +
                  title_of("Stage 4 • the calls") + list_rows_(rows) + detail)


def trued_framed():
    vals = (value_box(CONTENT_X, BODY_Y, LIST_ROW_W, "The calls fit", "312 m/s  −7") +
            value_box(CONTENT_X, BODY_Y + 112, LIST_ROW_W, "Calls", "15 on 4 stages"))
    acts = [("Keep 312 m/s", "was 319 m/s", True), ("Not now", "after the next stage", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of(f"Truing • {kit.RIFLE}") + vals +
                  kit.panel(DX, BODY_Y, DW, BODY_H, lambda w, h: calls_chart(w, h)))


def guided_framed():
    steps = "".join(label(CONTENT_X, BODY_Y + i * 112, LIST_ROW_W, w, BODY, sub) for i, (w, sub) in
                    enumerate([("1  Shoot at 760 m", "near the speed of sound"), ("2  Hold 7.4", "the drop it gives"),
                               ("3  Say where it went", "the group, high or low")]))
    detail = (kit.field_row(DX, BODY_Y, DW, 96, "Range", "762 m") +
              kit.field_row(DX, BODY_Y + 112, DW, 96, "The group", "0.3 low", current=True, typing=True) +
              value_box(DX, BODY_Y + 224, DW, "The velocity it fits • 12 slower", "851 m/s"))
    acts = [("Keep 851 m/s", "was 863 m/s", True), ("Not now", "", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("True the velocity • 6.5cm-140-24") + steps + detail)


B16_TITLE = "35.16 Truing from hits"
def B16():
    return (proposal(B16_TITLE, "In 35.18's frame: the calls a list, the open one's call beside it; over a match, "
                                "what the calls fit; at one range, guided. Never applied without Keep.") +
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
    acts = [("Add a rifle", "", False), ("Remove", "this rifle", False), ("Removed", "2 rifles", False)]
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
    """A page's rail in the tree: its actions in order, the main one in orange."""
    return kit.tch(*acts, d=main, note=None)


tn, ttree = kit.tn, kit.ttree

FIRST_TREE = ttree(
    "The first page • Planning station",
    tn("Match", rail_of("Next: stage n", "Load a match", "As shot", main="Next: stage n"),
       tn("Load a match", rail_of("Use this match", main="Use this match") +
          kit.tch(note="the files a list, the open one's checks beside it"), k="page", board="35.6"),
       tn("A stage", rail_of("Send", "How to shoot", "Targets", "Change", main="Send") +
          kit.tch(note="the dope a table; once on the rifle, the run takes How to shoot's place"),
          tn("How to shoot", rail_of("Done", main="Done") + kit.tch(note="the three ways a list"), k="page",
             board="35.10"),
          tn("Targets", rail_of("Next", "Aim", "North", main="Next") +
             kit.tch(note="the targets and the wind a list; a range typed in its row"),
             tn("Aim", rail_of("Set", main="Set"), k="page"),
             tn("North", rail_of("Set", main="Set") + kit.tch(note="Rifle · Bearing"), k="page"),
             k="page", board="35.3"),
          tn("Change the stage", rail_of("Done", "Add a shot", "As printed", main="Done"), k="page", board="35.7"),
          tn("Time the squad", rail_of("Next: a name", "Its hits", "Time again", main="Next: a name") +
             kit.tch(note="on the rifle, a timer paired"),
             tn("Its hits • Its score", kit.tch(note="the calls, or IPSC's zones"), k="page"),
             k="todo", cond=True, board="35.15 proposal"),
          tn("The calls", rail_of("Keep", main="Keep") + kit.tch(note="on the rifle, no timer"),
             k="todo", cond=True, board="35.16 proposal"),
          k="page", board="35.2"),
       tn("An IPSC stage", rail_of("Walk it", "Plans", main="Walk it"),
          tn("Walk it", rail_of("Next", "Previous", main="Next"), k="page"),
          tn("Plans", rail_of("Use plan", "Make my own", main="Use plan"), k="page"),
          k="todo", cond=True, board="35.14 proposal"),
       tn("The match, as shot", rail_of("Save") + kit.tch(note="the stages a list, the open one's wind and hits"),
          k="todo", board="35.17 proposal"),
       k="root", board="35.1"),
    tn("Practice", rail_of("Send", "Add a target", main="Send") +
       kit.tch(note="the targets and the wind a list"), k="todo", board="35.13 proposal"),
    tn("Dope card", rail_of("Send", "Save", main="Send") + kit.tch(note="From · To · Step · Wind above the table"),
       k="todo", board="35.13 proposal"),
    tn("Weather", kit.tch("Kestrel", "By hand", note="the values; the wind's dial; in use over 2 · 5 · 10 min"),
       k="root", board="35.4"),
    tn("Rifles", rail_of("Use this rifle", "Add a rifle", "Remove", "Removed", main="Use this rifle") +
       kit.tch(note="found by typing; the open one's values beside it, as its Kestrel sent them"),
       tn("Add a rifle", kit.tch("Kestrel 5700", "Kestrel LiNK"),
          tn("Kestrel 5700", rail_of("Keep", main="Keep") + kit.tch(note="its guns as they arrive; tap to tick"), k="page"),
          tn("Kestrel LiNK", rail_of("Stop") + kit.tch(note="waits as a Kestrel 5700 for the phone"), k="page"),
          k="page"),
       tn("Truing", rail_of("Keep", "Not now", main="Keep") + kit.tch(note="from a match's calls, or guided"),
          k="todo", board="35.16 proposal"),
       tn("The log", kit.tch(note="matches, practice, truing, by date"), k="todo", board="35.17 proposal"),
       tn("Removed", rail_of("Put back", "Remove for good", main="Put back"), k="page", cond=True),
       k="root", board="35.5"),
    tn("Settings", kit.tch(note="the groups a list, the open one beside it"),
       tn("Links", rail_of("Pair", "Forget")),
       tn("Wi-Fi"),
       tn("Screen", kit.tch("Light", "Dark", note="Skin; Brightness; Sleep after")),
       tn("This station", rail_of("Check")),
       tn("The card"),
       tn("The squad's units", rail_of("Update", main="Update"), k="todo", cond=True, board="35.17 proposal"),
       k="todo", board="35.12 proposal"))

EVERY_PAGE_TREE = ttree(
    "On every page",
    tn("The rail", kit.tch(note="up to four actions, the main one first, in orange")),
    tn("The title line", kit.tch(note="Back, then the page's name; none on the first page")),
    tn("Status", kit.tch(note="from the rail's foot: the battery, then each link; the keyboard only when it stops "
                              "answering"), k="info"),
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
                '<span><b>a · b · c</b>: its rail, <span style="color:#b34d00">the main action</span> in orange</span>'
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
                                               "that opens it, with its rail. A page is at most three steps from the "
                                               "first page; Aim and North, which set one thing and go back, a fourth.") +
            row(col(1264, TREE_LEGEND_), top=20) +
            row(col(760, FIRST_TREE), col(468, EVERY_PAGE_TREE, '<div style="height:28px"></div>', LATER_TREE_),
                top=24))


def frame_label(words):
    return (f'<div style="font:600 15px/20px Inter,sans-serif;color:#55555a;letter-spacing:.04em;margin-bottom:12px">'
            f'{words}</div>')


B18_TITLE = "35.18 The frames"
def B18():
    return (title(B18_TITLE, "Two parts: the rail, a main action and up to three more, and six lines of status; "
                                "the content, a line for Back and the title, then everything else. Sizes in px on "
                                "the 1280 × 720 screen.") +
            row(col(1280, frame_label("A PAGE"), frame_screen()), top=28) + row(places_table(), top=20) +
            row(col(1280, frame_label("THE FIRST PAGE: PLACES TO GO"), first_page_screen()), top=48) +
            row(places_rows(FIRST_PLACES), top=20) +
            row(col(1280, frame_label("A QUESTION: THE CONTENT IS THE QUESTION, THE RAIL ITS ANSWERS"),
                    question_screen()), top=48) + row(question_table(), top=20) +
            row(col(1280, frame_label("AN ACTION THAT CAN'T BE UNDONE: A DIALOG OVER THE PAGE"), dialog_screen()),
                top=48) + row(places_rows(DIALOG_PLACES), top=20) +
            row(col(1280, frame_label("A FIELD REACHED BY THE KEYS: TYPED IN PLACE"), in_place_screen()), top=48) +
            row(places_rows(TYPING_PLACES), top=20) +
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


B20_TITLE = "35.20 Her rail as the stage stands"


def _rail_mood(mood, make):
    """A screen drawn with her rail in one of its moods (the girls' skins; Standard's glass has none)."""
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
    return (title(B20_TITLE, "In the girls' skins her rail follows the stage: the same picture, only her face and "
                                "a hand change. Standard's glass stays as it is.") + row(grid, top=28))


# ---- 35.21, the frame without the rail ------------------------------------------------------------------------------
# The rail took 224 px of the width on every page, most of it empty: one to three actions, three status lines. Its
# status moves into the title row, which every page has already, and its actions into the content, so the content
# gains the width and no row of height is lost.

ROW_Y, ROW_H, BAND_H = 16, 96, 128       # the top row: Back, the title, the status; her band behind it
BODY21_X, BODY21_Y, BODY21_W, BODY21_H = 16, 128, 1248, 576
STATUS21_W = 192                         # the status: the battery and its percent, then up to five devices, two rows
BAND_ART = {"deepseek": "deepseek_band.jpg"}


def band():
    """In her skin, her world in landscape behind the top row, her face where the row is most often empty (after
    the title); on Standard the row lies on the page's wash, nothing behind it."""
    if kit.SKIN == "standard":
        return ""
    import base64
    import io
    from PIL import Image
    img = Image.open(kit.EDITIONS / "art" / BAND_ART[kit.SKIN]).convert("RGB").resize((1280, BAND_H), Image.LANCZOS)
    buf = io.BytesIO()
    img.save(buf, "JPEG", quality=88)
    uri = "data:image/jpeg;base64," + base64.b64encode(buf.getvalue()).decode()
    return (f'<div style="position:absolute;left:0;top:0;width:1280px;height:{BAND_H}px;border-radius:6px 6px 0 0;'
            f'background:url({uri}) 0 0/100% 100%;-webkit-mask:linear-gradient(#000 {BAND_H - 16}px,transparent)">'
            f'</div>')


def veil(x, w):
    """Her paper behind words on her picture (the title, the status), so they read on it."""
    if kit.SKIN == "standard":
        return ""
    return (f'<div style="position:absolute;left:{x - 12}px;top:{ROW_Y - 4}px;width:{w + 24}px;height:{ROW_H + 8}px;'
            f'border-radius:22px;background:{kit.paper(0.82)}"></div>')


def top_screen(title_w=240, back=True, body=None):
    """A page in the frame without the rail: Back, the title, the status in the top row; the rest the content's."""
    out = [band()]
    sx = 1264 - STATUS21_W
    tx = 16 + 96 + 16
    tw = sx - 16 - tx                    # the title: everything from Back to the status
    out.append(veil(sx, STATUS21_W))
    if back:                             # no Back, no title: the first page
        out.append(slot(16, ROW_Y, 96, ROW_H, "Back<br>96 × 96", f"background:{kit.paper(0.82)}" if kit.SKIN != "standard" else ""))
        out.append(veil(tx, min(title_w, tw)) +
                   slot(tx, ROW_Y, tw, ROW_H, f'<span style="align-self:flex-start;padding-left:24px">Title, its words'
                                              f'<br>{tw} × 96</span>', "border-style:dotted"))
    places = [(sx, ROW_Y + 4, 96, "1  ·  %")] + [(sx + 104 + i * 48, ROW_Y + 4, 40, str(i + 2)) for i in range(2)] + \
             [(sx + i * 48, ROW_Y + 52, 40, str(i + 4)) for i in range(3)]
    for px, py, pw, words in places:
        out.append(slot(px, py, pw, 40, f'<span style="font-size:20px">{words}</span>', "border-radius:10px;border-width:1px"))
    out.append(body if body is not None else
               slot(BODY21_X, BODY21_Y, BODY21_W, BODY21_H, f"Content, its actions too<br>{BODY21_W} × {BODY21_H}"))
    return top_shell("".join(out))


def top_shell(inner):
    """The screen: the page's material under everything, no rail."""
    page_ = kit.backdrop()[0]
    html_ = (f'<div class="scr" data-bd="1" style="position:relative;padding:0;width:1280px;height:720px;'
             f'border-radius:6px;color:#fff"><div style="position:absolute;left:0;top:0;width:1280px;height:720px;'
             f'border-radius:inherit;background:url({page_}) 0 0/100% 100%"></div>{inner}</div>')
    return kit.themed(html_)


def in_skin(name, make):
    kit.set_skin(name)
    try:
        return kit.skinned(make())
    finally:
        kit.set_skin("standard")




def first21():
    w, h = (BODY21_W - 48) // 4, (BODY21_H - 16) // 2
    places = "".join(slot(BODY21_X + c * (w + 16), BODY21_Y + r * (h + 16), w, h, f"Place {r * 4 + c + 1}<br>{w} × {h}")
                     for r in range(2) for c in range(4))
    return top_screen(back=False, body=places)


TOP_PLACES = [("Back", "96 × 96", "Top left, as before: Esc. The first page has none, and no title either."),
              ("Title", "from Back to the status", "The page's name at 32 px from x 128; its place runs to the "
                                                   "status, its words as long as they are. In her skins her paper "
                                                   "lies behind the words only, so her face shows in the rest."),
              ("Status 1 to 6", "96 × 40, 40 × 40", "At the row's right end, two rows: the battery and its percent, then "
                                                     "each device linked by its own icon, its state by colour; the "
                                                     "keyboard only when it stops answering."),
              ("Her band", "1280 × 128", "Her skins only: her world in landscape behind the row, her face after the "
                                         "title; her paper behind the words on it. Standard has none."),
              ("Content", f"{BODY21_W} × {BODY21_H}", "Everything the page shows, its actions too, where the "
                                                          "page needs them: no main action. Enter presses what is "
                                                          "ringed, and a page opens with its next step ringed. 224 px "
                                                          "wider than the rail's frame.")]


# 35.2 drawn in 35.21's frame: the stage's page, to judge the frame on a real page before the others

STATUS21_COL = 168                       # a status line in the row: its icon and its word at 24 px


def status21(links=("Rifle", "Kestrel"), live=("Kestrel",), battery=82):
    """The status at the row's right end, two lines to a column, the battery first."""
    lines = [f'<div style="display:flex;align-items:center;gap:4px;height:36px">{kit._svg(26, kit.rail_icon("battery"))}'
             f'<div style="width:14px"></div><div style="margin-left:4px;font-size:{CAP}px;line-height:28px">'
             f'{battery}%</div></div>'] + [kit.link_line(n, "live" if n in live else "quiet") for n in reversed(links)]
    cols = -(-len(lines) // 2)
    x0 = 1264 - cols * STATUS21_COL
    out = veil(x0 + 8, cols * STATUS21_COL - 8)
    for i, ln in enumerate(lines):
        out += box(1264 - (i // 2 + 1) * STATUS21_COL + 16, ROW_Y + 8 + (i % 2) * 44, STATUS21_COL - 16, 36, ln)
    return out, x0


def row21(title_words, status=None):
    """The top row of a page: Back, its title, its status; her band behind it in her skins."""
    st, sx = status if status else status21()
    tx = 16 + 96 + 16
    words = fit(title_words, BODY, sx - 16 - tx)
    return (band() + st + back(16, ROW_Y) + veil(tx, round(kit.plex_len(words, BODY)) + 24) +
            kit.page_title(tx + 12, ROW_Y, words, w=sx - 16 - tx))


STAGE21_ACT_Y = BODY21_Y + BODY21_H - 96
DOPE21_COLS = [("Target", 300), ("Range", 220), ("Size, mil", 200), ("Drop, mil", 220), ("Wind, mil", 284)]
DOPE21_ROWS = (STAGE21_ACT_Y - 16 - BODY21_Y - TABLE_HEAD_H - 8) // TABLE_ROW_H


def stage21(state="send", ring=True, timer=False):
    """The stage's page without the rail: the dope across the width, the stage's actions in a row at its foot, in
    the order a stage is worked (put right, ranged, planned, sent); Send at the right end, ringed when it is next."""
    sent = state == "on"
    run = (("Time", "the squad") if timer else ("The calls", "after the run")) if sent else ("How to shoot", "no plan yet")
    send = (("Send", "to the rifle") if not sent else (f"{kit.CHECK_INLINE} On the rifle", "since 08:42"))
    acts = [("Change", "the stage"), ("Targets", "range, aim"), run, send]
    w = (BODY21_W - 3 * 16) // 4
    row_ = ""
    for i, (a, sub) in enumerate(acts):
        x = BODY21_X + i * (w + 16)
        row_ += card(x, STAGE21_ACT_Y, w, 96, centred(a, BODY, sub=sub, sub_colour=CAPTION))
        if ring and i == len(acts) - 1:
            row_ += box(x, STAGE21_ACT_Y, w, 96, "", RING)
    return top_shell(row21("Stage 4 • Port holes") + dope_table(kit.PORT, cols=DOPE21_COLS, rows=DOPE21_ROWS) + row_)


B2N_TITLE = "35.2 A stage, without the rail"


def B2N():
    return (proposal(B2N_TITLE, "The stage's page in 35.21's frame: its dope across the width, its actions in a row "
                                "at the foot in the order a stage is worked, Send at the end, ringed while it is the "
                                "next step (Enter).") +
            row(stage21(), top=28) +
            row(col(1280, frame_label("THE SAME IN DEEPSEEK'S SKIN"), in_skin("deepseek", stage21)), top=48) +
            row(col(1280, frame_label("ON THE RIFLE, NO TIMER: THE SHOOTER'S CALLS TAKE HOW TO SHOOT'S PLACE"),
                    stage21("on", ring=False)), top=48))


B21_TITLE = "35.21 The frame without the rail"


def B21():
    return (proposal(B21_TITLE, "The rail goes: its status moves into the title row every page already has, its "
                                "actions into the content. The content gains the rail's width, and no height is lost. "
                                "Sizes in px on the 1280 × 720 screen.") +
            row(col(1280, frame_label("A PAGE"), top_screen()), top=28) +
            row(col(1280, frame_label("THE SAME IN DEEPSEEK'S SKIN: HER WORLD BEHIND THE ROW"),
                    in_skin("deepseek", lambda: top_screen())), top=48) +
            row(places_rows(TOP_PLACES), top=20) +
            row(col(1280, frame_label("THE FIRST PAGE: NO BACK, NO TITLE"), first21()), top=48) +
            row(col(1280, frame_label("THE SAME IN DEEPSEEK'S SKIN"), in_skin("deepseek", first21)), top=48))


BOARDS = [("35.0_station_tree", "StationTree", B0T_TITLE, B0T),
          ("35.0_station_first", "StationFirst", B0F_TITLE, B0F),
          ("35.1_station_match", "StationMatch", B1_TITLE, B1),
          ("35.6_station_load", "StationLoad", B6_TITLE, B6),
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
          ("35.21_station_frame_top", "StationFrameTop", B21_TITLE, B21),
          ("35.21_station_stage_top", "StationStageTop", B2N_TITLE, B2N)]
