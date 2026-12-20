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


def list_row(x, y, w, h, name, line, here=False, focus=False):
    """A row of a list whose page opens beside it: the open one has the pale fill (where you are)."""
    return card(x, y, w, h, stacked([(name, BODY, "#fff"), (line, CAP, CAPTION)], pad=20), CURRENT if here else kit.GREY,
                focus=focus)


def say(x, y, w, h, words):
    """A line or two of caption words on a page, wrapped: information, so no fill."""
    return box(x, y, w, h, f'<div style="height:100%;display:flex;align-items:center;font-size:{CAP}px;'
                           f'line-height:30px;color:{CAPTION}">{words}</div>')


def page_head(x, y, w, words, sub):
    """The open page's name over its rows: information, so no fill."""
    return box(x, y, w, 64, stacked([(words, BODY, "#fff"), (sub, CAP, CAPTION)], pad=0, gap=0))


# ---- 35.12 Settings --------------------------------------------------------------------------------------------------

SET_LW = 380
SETTINGS = [("Links", "rifle, Kestrel, timer"), ("Wi-Fi", "for match files and updates"),
            ("Screen and keys", "light • the keypad"), ("The card", "12.4 GB free"),
            ("This station", "name, time, version")]


def skin_name():
    return {"standard": "Standard", "claude": "Claude", "deepseek": "DeepSeek"}[kit.SKIN]


def settings_frame(open_, inner, keys):
    rx = X0 + SET_LW + GAP
    head_ = page_title(X0, EDGE, "Settings", "the station's own; the rifle's unit keeps its", w=CW)
    lst = "".join(list_row(X0, 128 + i * 104, SET_LW, 96, n, l, here=(n == open_)) for i, (n, l) in enumerate(SETTINGS))
    return screen(rail("settings") + head_ + lst + inner(rx, CW - SET_LW - GAP) + key_strip(X0, 656, CW, keys))


def device_row(x, y, w, name, state, words, button):
    """A paired device: its link icon as on the rail (a colour and a shape), its name, what it is doing, and the one
    thing to do with it."""
    c = {"off": kit.OFF, "quiet": ORANGE, "live": kit.LIVE}[state]
    icon = kit.rail_icon("bluetooth", c)
    if state == "off":
        icon += f'<path d="M3 3 L21 21" stroke="{c}" stroke-width="2.6" stroke-linecap="round"></path>'
    bw = 168
    info = (f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 4px;box-sizing:border-box">'
            f'{kit._svg(36, icon)}<div style="flex:1;min-width:0">'
            f'{stacked([(name, BODY, "#fff"), (words, CAP, CAPTION)], pad=0, gap=0)}</div></div>')
    return box(x, y, w - bw - GAP, 96, info) + card(x + w - bw, y, bw, 96, centred(button, BODY))


def links_page(x, w):
    return (page_head(x, 128, w, "Links", "each paired once, then it connects by itself") +
            device_row(x, 208, w, "Rifle", "quiet", "HUD-1234567 • connected", "Forget") +
            device_row(x, 312, w, "Kestrel", "live", "Kestrel 5700 • readings now", "Forget") +
            device_row(x, 416, w, "Timer", "off", "none paired", "Pair") +
            say(x, 528, w, 96, "Pair one: pick it from those in reach. A unit or a timer asks its owner once."))


def screen_page(x, w):
    hw = (w - GAP) // 2
    tw = 160                    # Light and Dark, then the skin the station wears (ADR-035 "Skins")
    return (page_head(x, 128, w, "Screen and keys", "") +
            choice(x, 208, tw, 96, "Light", picked=True) + choice(x + tw + GAP, 208, tw, 96, "Dark") +
            kit.value_row(x + 2 * (tw + GAP), 208, w - 2 * (tw + GAP), 96, "Skin", skin_name()) +
            kit.value_row(x, 312, w - 2 * (96 + GAP), 96, "Brightness", "80%") +
            card(x + w - 2 * 96 - GAP, 312, 96, 96, centred("−", 40)) +
            card(x + w - 96, 312, 96, 96, centred("+", 40)) +
            kit.value_row(x, 416, w, 96, "Sleep after", "5 min", "the keyboard closed: 1 min") +
            choice(x, 520, hw, 96, "Keys as they come", picked=True) +
            choice(x + hw + GAP, 520, hw, 96, "Keypad always"))


def station_page(x, w):
    bw = 220
    return (page_head(x, 128, w, "This station", "") +
            kit.value_row(x, 208, w, 96, "Name", "STATION-3F2A", "on Wi-Fi, for match files") +
            kit.value_row(x, 312, w, 96, "Date and time", "18 Dec 21:40", "from the Kestrel") +
            kit.value_row(x, 416, w - bw - GAP, 96, "Version", "0.4.2", "the newest") +
            card(x + w - bw, 416, bw, 96, centred("Check", BODY, sub="for an update", sub_colour=CAPTION)) +
            say(x, 528, w, 96, "From GitHub, as the rifle's unit is updated; the Wi-Fi must reach the internet."))


B12_TITLE = "35.12 Settings"
def B12():
    keys = [("↑ ↓", "settings"), ("Tab", "its rows"), ("Esc", "the match")]
    return (proposal(B12_TITLE, "The station's own settings, laid out as an iPad's: the list on the left, the open page "
                                "on the right. Nothing the rifle's unit or the other parts already hold.") +
            row(settings_frame("Links", links_page, keys), top=28) +
            row(col(1280, head("SCREEN AND KEYS"), settings_frame("Screen and keys", screen_page, keys)), top=32) +
            row(col(1280, head("THIS STATION"), settings_frame("This station", station_page, keys)), top=32) +
            row(col(400, head("WHAT IT HOLDS"),
                    note("<b>Links</b>: the rifle's unit, the Kestrel and later the timer, each with its icon as on "
                         "the rail and what it is doing; <b>Forget</b> or <b>Pair</b>. <b>Wi-Fi</b>: the network "
                         "match files and updates come over. <b>Screen and keys</b>: light or dark, brightness, "
                         "sleep, and the keys: as they come (the keyboard while it is latched, the keypad on screen for numbers) or the keypad always, for gloves. <b>The card</b>: its space, the matches "
                         "and rifles on it. <b>This station</b>: its name, the time, its version.")),
                col(400, head("WHAT IT DOES NOT HOLD"),
                    note("Units and the card's size are the rifle's unit's: mil and metres, and 10, 12 or 15 rows, "
                         "read at each sync, never set twice. The rifles are in <b>Rifles</b>, the weather in "
                         "<b>Weather</b>: each value is set where it is used."),
                    note("No main action: a setting is changed where it is, and kept at once. Nothing asks first: "
                         "every setting can be changed back.")),
                col(400, head("TO SETTLE"),
                    note("The time from the Kestrel at each link, else set by hand. The name on Wi-Fi made from the "
                         "station's own number, as the unit's is. Whether Wi-Fi is off unless a match file or an "
                         "update is fetched, to save the battery.")), gap=40))


# ---- 35.13 Practice and the dope card ---------------------------------------------------------------------------------

def no_match_screen():
    """The Match part with no match loaded: what can be done without one."""
    head_ = page_title(X0, EDGE, "Match", "none loaded", w=CW)
    cw = (CW - 2 * GAP) // 3
    big = lambda i, label, sub, main=False: (
        action(X0 + i * (cw + GAP), 128, cw, 400, label, sub, size=40) if main else
        card(X0 + i * (cw + GAP), 128, cw, 400, centred(label, 40, sub=sub, sub_colour=CAPTION, sub_size=BODY)))
    keys = [("← →", "choose"), ("Enter", "open"), ("W R S", "the other parts")]
    load = big(0, "Load a match", "from the card or Wi-Fi", True)
    if kit.SKIN != "standard":       # her picture fills the main action: the page has nothing else to read
        load = card(X0, 128, cw, 400, f'<div data-clip style="height:100%;display:flex;flex-direction:column;align-items:center;'
                    f'padding-top:28px;box-sizing:border-box;overflow:hidden;border-radius:22px">'
                    f'<div style="font-size:40px;line-height:46px;color:{kit.ON}">Load a match</div>'
                    f'<div style="font-size:{BODY}px;line-height:38px;color:{kit.ON}">from the card or Wi-Fi</div>'
                    f'<img src="{kit.picture(kit.SKINS[kit.SKIN]["load_art"], 260)}" height="260" '
                    f'style="margin-top:auto;display:block"></div>', bg=kit.MAIN)
    return screen(rail("match") + head_ + load +
                  big(1, "Practice", "a target or a few, by hand") + big(2, "Dope card", "ranges from, to, a step") +
                  kit.say_line(X0, 560, CW, "Practice and the dope card use the rifle in use and the weather now.") +
                  key_strip(X0, 656, CW, keys))


PRACTICE = [("T1", 100, None, None, None), ("T2", 150, None, None, None)]


def practice_screen():
    lw = kit.LW3
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Practice", f"by hand • {kit.RIFLE}", w=lw - 96 - GAP)
    rows = kit.target_row(X0, 128, lw, 96, PRACTICE[0]) + \
        kit.target_row(X0, 232, lw, 96, PRACTICE[1], current=True, typing="15")
    rows += card(X0, 336, lw, 96, centred("Add a target", BODY))
    rows += kit.field_row(X0, 440, lw, 96, "Wind", f"{kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s",
                          sub="from 3:00, across")
    kx, kw = X0 + lw + GAP, CW - lw - GAP
    send = action(kx, EDGE, kw, 96, "Send to the rifle", "then Pull on the rifle")
    keys = [("0 … 9", "range"), ("Enter", "keep it"), ("↑ ↓", "targets"), ("Esc", "back")]
    return screen(rail("match") + head_ + rows + send + kit.keypad(kx, 128, kw, kh=104, main=False) + key_strip(X0, 656, CW, keys))


DOPE_WINDS = (1, 2, 3, 4)


def dope_card_table(x, y, w, h, ranges):
    """The holds, a row a range, and the wind across at full value for each speed: as a printed range card."""
    cols = [("Range", 128), ("Drop", 120)] + [(f"{v} m/s", (w - 40 - 248) // len(DOPE_WINDS)) for v in DOPE_WINDS]
    rh = (h - 44) // len(ranges)
    cell = lambda t, cw_, size=BODY, c="#fff", al="left": (
        f'<div style="width:{cw_}px;flex:none;font-size:{size}px;color:{c};text-align:{al}">{t}</div>')
    hd = "".join(cell(n, cw_, CAP, CAPTION) for n, cw_ in cols)
    out = f'<div style="display:flex;height:44px;align-items:center;padding:0 20px">{hd}</div>'
    for i, r in enumerate(ranges):
        vals = [f"{r} m", f"{kit.elev(r):.1f}"] + [f"{kit.wind_hold(r, v):.1f}" for v in DOPE_WINDS]
        bg = "background:#424242;border-radius:12px;" if i % 2 else ""
        out += (f'<div style="display:flex;height:{rh}px;align-items:center;padding:0 20px;{bg}">' +
                "".join(cell(v, cw_) for v, (_, cw_) in zip(vals, cols)) + '</div>')
    return box(x, y, w, h, out)


def dope_screen():
    lw = 340
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Dope card", f"{kit.RIFLE} • the weather now",
                                       w=CW - 96 - 2 * GAP - 300 - 220)
    acts = (card(X0 + CW - 300 - GAP - 220, EDGE, 220, 96, centred("Save", BODY, sub="to print", sub_colour=CAPTION)) +
            action(X0 + CW - 300, EDGE, 300, 96, "Send to the rifle", "11 rows of its 12"))
    fields = (kit.field_row(X0, 128, lw, 96, "From", "50 m") + kit.field_row(X0, 232, lw, 96, "To", "300 m") +
              kit.field_row(X0, 336, lw, 96, "Step", "25 m", current=True) +
              kit.field_row(X0, 440, lw, 96, "Wind", "2.0 m/s", sub="sent with it") +
              kit.say_line(X0, 544, lw, "Winds across: 1 to 4 m/s"))
    table = dope_card_table(X0 + lw + GAP, 128, CW - lw - GAP, 512, list(range(50, 301, 25)))
    keys = [("0 … 9", "the step"), ("↑ ↓", "from, to, step, wind"), ("Enter", "send"), ("Esc", "back")]
    return screen(rail("match") + head_ + acts + fields + table + key_strip(X0, 656, CW, keys))


# ---- the IPSC stage drawn: made up for the boards, shaped as a medium course is in a match book ----------------------
# metres: x across the bay (0 the start box), y downrange. Paper targets are shot twice, plates once.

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


B13_TITLE = "35.13 Practice and the dope card"
def B13():
    return (proposal(B13_TITLE, "Shooting without a match: a target or a few typed by hand, as a stage of 35.3; and a "
                                "dope card of many ranges, sent to the rifle or saved to print. Both use the rifle in "
                                "use and the weather now.") +
            row(no_match_screen(), top=28) +
            row(col(1280, head("PRACTICE: A STAGE MADE BY HAND"), practice_screen()), top=32) +
            row(col(1280, head("THE DOPE CARD"), dope_screen()), top=32) +
            row(col(400, head("PRACTICE"),
                    note("No new flow: on the unit a single target is the target card with one row, so here it is a "
                         "stage of 35.3 made by hand. Type a range, <b>Add a target</b> for more, the wind as on any "
                         "stage, then <b>Send to the rifle</b>. Directions are not asked: with one target the wind's "
                         "clock is on its own line."),
                    note("Kept until the next practice, so a session at the range can be picked up after a break.")),
                col(400, head("THE DOPE CARD"),
                    note("<b>From</b>, <b>To</b> and <b>Step</b>, typed; the table follows at once. The drop, and the "
                         "wind across at 1 to 4 m/s at full value, as a printed range card; the "
                         "station's own winds, so it reads at a glance and in the sun."),
                    note("<b>Send to the rifle</b> puts it on the unit's dope card as its rows, with the wind typed "
                         "under the fields: the unit shows one wind. More ranges than its card holds (10, 12 or 15, "
                         "read at sync) is said on the button, as a tag.")),
                col(400, head("SAVED, TO PRINT"),
                    note("<b>Save</b> writes the card as a picture and as a table on the microSD card, named by the "
                         "rifle and the date, for printing at home and taping to the stock: the card that works when "
                         "every battery is flat.")), gap=40))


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


def plan_row(x, y, w, n, place, ts, reload_=False, here=False, tap=True):
    count = sum(shots(t) for t in ts)
    disc = (f'<div style="flex:none;width:44px;height:44px;border-radius:22px;background:#fff;color:#121214;'
            f'font-size:26px;font-weight:600;display:flex;align-items:center;justify-content:center">{n}</div>')
    line = "  ".join(ts) + f" • {count} rounds"
    sub = (f'<div style="flex:none">{tag("Reload first", CAP, pad=8)}</div>' if reload_ else "")
    inner = (f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 16px;box-sizing:border-box">'
             f'{disc}<div style="flex:1;min-width:0">{stacked([(place, BODY, "#fff"), (line, CAP, CAPTION)], pad=0)}'
             f'</div>{sub}</div>')
    return card(x, y, w, 96, inner, CURRENT if here else kit.GREY, tap=tap)


def ipsc_head(sub_title, right=""):
    return (back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Stage 2 • Medium course", sub_title,
                                        w=CW - 96 - 2 * GAP - 480) + right)


def ipsc_stage_screen():
    lw = 560
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    right = (card(X0 + CW - 480, EDGE, 220, 96, centred("Plans", BODY, sub="A of 2, the agent's", sub_colour=CAPTION)) +
             action(X0 + CW - 244, EDGE, 244, 96, "Walk it", "step by step"))
    rl = reloads(ROUTE)
    rows = "".join(plan_row(X0, 128 + i * 104, lw, n, PLACES[n], ts, rl.get(n), tap=False)
                   for i, (n, _, ts) in enumerate(ROUTE))
    total = sum(shots(t) for _, _, ts in ROUTE for t in ts)
    sums = kit.say_line(X0, 544, lw, f"{total} of 24 rounds • 13 targets • 1 reload • about 16.2 s", h=96)
    pic = kit.panel(rx, 128, rw, 512, lambda w, h: bay(w, h))
    keys = [("Enter", "walk it"), ("P", "plans"), ("B", "the brief"), ("Esc", "the match")]
    return screen(rail("match") + ipsc_head("24 rounds to be scored • Production", right) + rows + sums +
                  pic + key_strip(X0, 656, CW, keys))


def plans_screen():
    lw = 440
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Plans • Stage 2", "written by the agent with the match file",
                                       w=CW - 96 - 2 * GAP - 300)
    use = action(X0 + CW - 300, EDGE, 300, 96, "Use plan B", "A is in use now")
    rows = ""
    for i, (k, name, route, est, _) in enumerate(PLANS):
        tick = f'<div style="flex:none;width:28px">{kit.CHECK if k == "A" else ""}</div>'
        line = f"{len(route)} places • {len(reloads(route))} reload • {est}"
        inner = (f'<div style="height:100%;display:flex;align-items:center;gap:12px;padding:0 16px;'
                 f'box-sizing:border-box">{tick}<div style="flex:1;min-width:0">'
                 f'{stacked([(f"{k}  {name}", BODY, "#fff"), (line, CAP, CAPTION)], pad=0)}</div></div>')
        rows += card(X0, 128 + i * 104, lw, 96, inner, CURRENT if k == "B" else kit.GREY, focus=(k == "B"))
    rows += card(X0, 336, lw, 96, centred("Make my own", BODY, sub="from A, changed by hand", sub_colour=CAPTION))
    why = kit.say_line(X0, 448, lw, PLANS[1][4], h=176)
    pic = kit.panel(rx, 128, rw, 512, lambda w, h: bay(w, h, ROUTE_B))
    keys = [("↑ ↓", "plans"), ("Enter", "use this plan"), ("Esc", "back")]
    return screen(rail("match") + head_ + use + rows + why + pic + key_strip(X0, 656, CW, keys))


def walk_screen(step=1):
    """The walkthrough, one place at a time, big enough to read while walking: where, what, how many, what next."""
    n, _, ts = ROUTE[step]
    lw = 560
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Walk it • Stage 2", f"place {n} of {len(ROUTE)}",
                                       w=lw - 96 - GAP)
    count = sum(shots(t) for t in ts)
    fired = sum(shots(t) for _, _, tt in ROUTE[:step + 1] for t in tt)
    big = box(X0, 128, lw, 400,
              f'<div style="display:flex;flex-direction:column;gap:8px;padding:8px 4px">'
              f'<div style="font-size:48px;line-height:56px">{PLACES[n]}</div>'
              f'<div style="font-size:48px;line-height:56px">{"&nbsp; ".join(ts)}</div>'
              f'<div style="font-size:{BODY}px;line-height:40px">{count} rounds • {fired} fired, {MAG - fired} left</div>'
              f'<div style="font-size:{BODY}px;line-height:40px;margin-top:24px">Then: {tag("reload")} on the way to '
              f'3, the centre</div></div>')
    bw = (lw - GAP) // 2
    nav = (card(X0, 544, bw, 96, centred("Back", BODY, sub="1, the start box", sub_colour=CAPTION)) +
           action(X0 + bw + GAP, 544, bw, 96, "Next", "3, the centre"))
    pic = kit.panel(rx, 128, rw, 512, lambda w, h: bay(w, h, here=n))
    keys = [("→", "next"), ("←", "back"), ("Esc", "the stage")]
    return screen(rail("match") + head_ + big + nav + pic + key_strip(X0, 656, CW, keys))


B14_TITLE = "35.14 An IPSC stage: the plan, with the agent's help"
def B14():
    return (proposal(B14_TITLE, "A discipline with no dope: the stage's page is its plan. The agent reads the match "
                                "book's brief and drawing, and writes the stage and its plans into the match file; "
                                "the station shows them, the shooter picks one or makes their own, and walks it.") +
            row(ipsc_stage_screen(), top=28) +
            row(col(1280, head("THE AGENT'S PLANS, SIDE BY SIDE"), plans_screen()), top=32) +
            row(col(1280, head("WALK IT: THE WALKTHROUGH, A PLACE AT A TIME"), walk_screen()), top=32) +
            row(col(400, head("THE STAGE'S PAGE"),
                    note("The match file's <b>discipline</b> (IPSC, USPSA) turns the stage page from dope to a plan: "
                         "each place in order, the targets shot from it, its rounds, and where the magazine runs out "
                         "(a reload, tagged, on the way to the place that needs it). The bay from above beside it, "
                         "the places numbered and joined; black and grey, as orange in a picture is the wind."),
                    note("Under the list, the plan's sums in plain words: rounds against the brief's, targets, "
                         "reloads, the agent's time. A plan that misses a target or shoots more than 9 hits from one "
                         "place (the IPSC rules for handgun; each discipline its own) is tagged there, not refused.")),
                col(400, head("THE AGENT'S PART"),
                    note("Off the station, as it already writes the match file from a match book: the stage's bay as a "
                         "drawing it can place (walls, ports, fault lines, targets, no-shoots, steel), and one to three "
                         "plans, each with its reasons in a sentence and a time from the shooter's own pace."),
                    note("<b>Its pace learns</b>: with the timer (35.15) the station keeps each run's splits; the agent "
                         "times the next plans from them, not from a champion's. No app found does a shooter's plan "
                         "today: the scoring apps show results, the stage apps are for the match's staff.")),
                col(400, head("WALK IT"),
                    note("A place at a time, in the biggest type the station has: where, which targets, how many, "
                         "what comes next. <b>Next</b> and <b>Back</b>, or the arrows. For the walkthrough and the "
                         "wait before the run: never during it, as no one may help a shooter shoot (IPSC 8.6)."),
                    note("Never held up to sight the targets: the rules allow no sighting aid but the hands in a "
                         "walkthrough (IPSC 8.7.2), so the plan has no Aim. <b>Make my own</b> starts from a plan and "
                         "moves a target to another place by touch on the bay.")), gap=40))


# ---- 35.15 the timer and the squad ----------------------------------------------------------------------------------

TIMER_LINKS = ("Rifle", "Kestrel", "Timer")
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


def squad_row(x, y, w, n, name, line, state):
    right = "" if state != "done" else f'<div style="flex:none;font-size:{CAP}px;color:{CAPTION}">timed</div>'
    inner = (f'<div style="height:100%;display:flex;align-items:center;gap:16px;padding:0 20px;box-sizing:border-box">'
             f'<div style="flex:none;width:28px;font-size:{CAP}px;color:{CAPTION}">{n}</div>'
             f'<div style="flex:1;min-width:0">{stacked([(name, BODY, "#fff")] + ([(line, CAP, CAPTION)] if line else []), pad=0)}'
             f'</div>{right}</div>')
    return card(x, y, w, 96, inner, CURRENT if state == "next" else kit.GREY)


def squad_screen():
    lw = 440
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Squad • Stage 4", "4 shooters • the timer is ready",
                                       w=CW - 96 - 2 * GAP - 300)
    go = action(X0 + CW - 300, EDGE, 300, 96, "Next: Sam", "then start on the timer")
    rows = "".join(squad_row(X0, 128 + i * 104, lw, i + 1, *r) for i, r in enumerate(SQUAD))
    last = (kit.say_line(rx, 128, rw, "The last run: Alex") +
            box(rx, 176, rw, 96, stacked([("88.15 s", 48, "#fff"), ("10 shots • first at 3.21 s • 7 hits of 10",
                                                                   CAP, CAPTION)], pad=0)) +
            kit.panel(rx, 288, rw, 160, lambda w, h: shot_strip(w, h, ALEX)) +
            card(rx, 464, (rw - GAP) // 2, 96, centred("Its hits", BODY, sub="7 of 10", sub_colour=CAPTION)) +
            card(rx + (rw + GAP) // 2, 464, (rw - GAP) // 2, 96, centred("Time again", BODY, sub="asks first",
                                                                          sub_colour=CAPTION)))
    keys = [("Enter", "next shooter"), ("↑ ↓", "the squad"), ("Esc", "the stage")]
    return screen(rail("match", links=TIMER_LINKS, live=("Kestrel",)) + head_ + go + rows + last +
                  key_strip(X0, 656, CW, keys))


def running_screen():
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Sam • Stage 4", "the timer times; the station listens",
                                       w=CW - 96 - GAP)
    big = box(X0, 128, CW, 260,
              f'<div style="height:100%;display:flex;flex-direction:column;justify-content:center;align-items:center">'
              f'<div style="font-size:{BODY}px;color:{CAPTION}">shot 6</div>'
              f'<div style="font-size:120px;line-height:140px">47.5 s</div></div>')
    strip = kit.panel(X0, 404, CW, 160, lambda w, h: shot_strip(w, h, ALEX[:6]))
    words = kit.say_line(X0, 580, CW, "Stopped on the timer. Its time is kept on it too: a dropped link loses nothing.")
    keys = [("Esc", "the squad, the run goes on")]
    return screen(rail("match", links=TIMER_LINKS, live=("Kestrel", "Timer")) + head_ + big + strip + words +
                  key_strip(X0, 656, CW, keys))


ZONES = [("A", 19), ("C", 3), ("D", 1), ("Miss", 1), ("No-shoot", 0), ("Procedural", 0)]


def counter(x, y, w, caption, n):
    """A count the range officer calls: its name, the count, and − and + beside it."""
    bw = 96
    inner = (f'<div style="height:100%;display:flex;align-items:center;justify-content:space-between;padding:0 20px;'
             f'box-sizing:border-box;font-size:{BODY}px"><div>{caption}</div><div style="font-size:40px">{n}</div></div>')
    return (card(x, y, w - 2 * (bw + GAP), 96, inner, tap=False) +
            card(x + w - 2 * bw - GAP, y, bw, 96, centred("−", 40)) + card(x + w - bw, y, bw, 96, centred("+", 40)))


def ipsc_score_screen():
    cw = (CW - GAP) // 2
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Sam • Stage 2", "16.82 s from the timer • minor",
                                       w=CW - 96 - 2 * GAP - 300)
    keep = action(X0 + CW - 300, EDGE, 300, 96, "Keep", "next is Jo")
    counts = "".join(counter(X0 + (i // 3) * (cw + GAP), 128 + (i % 3) * 104, cw, z, n) for i, (z, n) in enumerate(ZONES))
    pts = 19 * 5 + 3 * 3 + 1 * 1 - 10
    sum_ = lambda cap, v: (f'<div><div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">{cap}</div>'
                           f'<div style="font-size:48px;line-height:56px">{v}</div></div>')
    sums = box(X0, 448, CW, 192,
               f'<div style="height:100%;display:flex;align-items:center;gap:64px;padding:0 20px">'
               f'{sum_("points", pts)}{sum_("time", "16.82 s")}{sum_("hit factor", f"{pts / 16.82:.4f}")}'
               f'{sum_("hits", "24 of 24")}</div>')
    keys = [("↑ ↓ ← →", "zones"), ("+ −", "count"), ("Enter", "keep"), ("Esc", "back")]
    return screen(rail("match", links=TIMER_LINKS, live=("Kestrel",)) + head_ + keep + counts + sums +
                  key_strip(X0, 656, CW, keys))


B15_TITLE = "35.15 The timer and the squad"
def B15():
    return (proposal(B15_TITLE, "The M5Stack StopWatch, paired as the third link, times the squad stage by stage: the "
                                "shooters in order, each run's shots as the timer heard them, then its hits; for IPSC "
                                "its score and hit factor.") +
            row(squad_screen(), top=28) +
            row(col(1280, head("A RUN: THE TIMER TIMES, THE STATION LISTENS"), running_screen()), top=32) +
            row(col(1280, head("AN IPSC RUN SCORED"), ipsc_score_screen()), top=32) +
            row(col(400, head("THE SQUAD"),
                    note("From the stage's page, <b>Time the squad</b>: the shooters in the order they shoot, from "
                         "the match file when the match book gives squads, else typed once for the match and kept. "
                         "<b>Next</b> sends the next name to the timer; the start is on the timer, as the unit's "
                         "timer starts on its button (ADR-006)."),
                    note("The timer is the third link, under the rifle and the Kestrel on the rail, in their colours "
                         "and shapes: green while a run is coming in.")),
                col(400, head("THE TIMER OWNS THE TIME"),
                    note("The StopWatch times on its own: the start beep, each shot it hears, the last; kept on it and "
                         "sent after, so a dropped link never loses a run. The station shows the shots as they come, "
                         "and nothing to press: the run is stopped on the timer, as the range officer does."),
                    note("A commercial timer can fill the same link later: the AMG Commander's Bluetooth link is "
                         "documented (a serial link carrying each shot's time and split).")),
                col(400, head("SCORED"),
                    note("PRS: the hits of the run, by target, from the spotter. IPSC: each zone counted as the range "
                         "officer calls it (A, C, D, misses, no-shoots, procedurals), and the points, the time and the "
                         "hit factor beside them: points less penalties, over the time, to four places (IPSC 9.2)."),
                    note("For the squad's own use, not the match's score: the official time is the range officer's "
                         "timer (IPSC 9.10). Each run kept, for the shooter's pace (35.14).")), gap=40))


# ---- 35.16 truing from hits -----------------------------------------------------------------------------------------

CALLS = [("T1", 53, "Hit", None), ("T2", 75, "Hit", None), ("T3", 98, "Low", "0.1"), ("T4", 125, "Hit", None),
         ("T5", 160, "Low", "0.2")]
# the match's calls: range m, vertical miss in mil (0 a hit), as the spotter called them over four stages
MATCH_CALLS = [(53, 0), (60, 0), (75, 0), (82, 0.0), (98, -0.1), (104, 0), (113, 0), (125, 0), (131, -0.1), (150, -0.15),
               (160, -0.2), (172, -0.2), (185, -0.25), (196, -0.3), (210, -0.35)]


def call_row(x, y, w, tid, r, call, by):
    """A target's call: Hit, Low or High, a shape each (the chosen one ticked), and by how much when the spotter said."""
    cw = 150
    lab = box(x, y, 200, 96, stacked([(tid, BODY, "#fff"), (f"{r} m", CAP, CAPTION)], pad=8))
    chips = "".join(choice(x + 200 + i * (cw + GAP), y, cw, 96, c, picked=(c == call)) for i, c in enumerate(
        ("Hit", "Low", "High")))
    amt = (kit.value_row(x + 200 + 3 * (cw + GAP), y, w - 200 - 3 * (cw + GAP), 96, "by", f"{by} mil") if by else
           box(x + 200 + 3 * (cw + GAP), y, w - 200 - 3 * (cw + GAP), 96, ""))
    return lab + chips + amt


def calls_screen():
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "Stage 4 • the calls", "where each shot went, as called",
                                       w=CW - 96 - 2 * GAP - 300)
    keep = action(X0 + CW - 300, EDGE, 300, 96, "Keep", "then the next stage")
    rows = "".join(call_row(X0, 128 + i * 104, CW, *c) for i, c in enumerate(CALLS))
    keys = [("1 2 3", "hit, low, high"), ("0 … 9", "by how much"), ("↑ ↓", "targets"), ("Enter", "keep")]
    return screen(rail("match") + head_ + keep + rows + key_strip(X0, 656, CW, keys))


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


def trued_screen():
    lw = 600
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, f"Truing • {kit.RIFLE}", "from the match's calls",
                                       w=CW - 96 - 2 * GAP - 300)
    keep = action(X0 + CW - 300, EDGE, 300, 96, "Keep 312 m/s", "was 319 m/s")
    chart = kit.panel(X0, 128, lw, 512, lambda w, h: calls_chart(w, h))
    facts = box(rx, 128, rw, 400,
                f'<div style="display:flex;flex-direction:column;gap:6px;padding:0 8px">'
                f'<div style="font-size:{CAP}px;color:{CAPTION}">the velocity the calls fit</div>'
                f'<div style="font-size:48px;line-height:56px">312 m/s <span style="font-size:{BODY}px;'
                f'color:{CAPTION}">−7</span></div>'
                f'<div style="font-size:{BODY}px;line-height:40px;margin-top:16px">15 calls on 4 stages</div>'
                f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">low past 130 m, growing with the '
                f'range: the bullet is slower than the rifle says</div></div>')
    no = card(rx, 544, rw, 96, centred("Not now", BODY, sub="ask again after the next stage", sub_colour=CAPTION))
    keys = [("Enter", "keep it"), ("Esc", "not now")]
    return screen(rail("rifles") + head_ + keep + chart + facts + no + key_strip(X0, 656, CW, keys))


def guided_screen():
    lw = 520
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "True the velocity • 6.5cm-140-24",
                                       "one range, a few shots", w=CW - 96 - 2 * GAP - 300)
    keep = action(X0 + CW - 300, EDGE, 300, 96, "Keep 851 m/s", "was 863 m/s")
    steps = box(X0, 128, lw, 512,
                f'<div style="display:flex;flex-direction:column;gap:18px;padding:0 4px;font-size:{BODY}px;'
                f'line-height:40px">'
                f'<div><span style="color:{CAPTION}">1</span>&nbsp; Shoot at about 760 m</div>'
                f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION};margin-top:-12px">before the bullet '
                f'slows near the speed of sound, where the velocity alone decides the drop</div>'
                f'<div><span style="color:{CAPTION}">2</span>&nbsp; Hold the drop it gives: 7.4</div>'
                f'<div><span style="color:{CAPTION}">3</span>&nbsp; Say where the group went</div></div>')
    seen = (kit.field_row(rx, 128, rw, 96, "Range", "762 m") +
            kit.field_row(rx, 232, rw, 96, "The group", "0.3 low", current=True) +
            box(rx, 336, rw, 200, stacked([("851 m/s", 48, "#fff"), ("12 slower: where the group went", CAP,
                                                                   CAPTION)], pad=8)) +
            card(rx, 544, rw, 96, centred("Not now", BODY)))
    keys = [("0 … 9", "how far"), ("↑ ↓", "low or high"), ("Enter", "keep it"), ("Esc", "not now")]
    return screen(rail("rifles") + head_ + keep + steps + seen + key_strip(X0, 656, CW, keys))


B16_TITLE = "35.16 Truing from hits"
def B16():
    return (proposal(B16_TITLE, "The rifle's velocity corrected from where the shots went: from the calls kept stage "
                                "by stage over a match, or from a few shots at one range, as the Kestrel's guided "
                                "truing does. Always offered, never applied without a yes.") +
            row(calls_screen(), top=28) +
            row(col(1280, head("OVER THE MATCH: WHAT THE CALLS SAY"), trued_screen()), top=32) +
            row(col(1280, head("AT ONE RANGE, GUIDED"), guided_screen()), top=32) +
            row(col(400, head("THE CALLS"),
                    note("After a stage, from its page: each target <b>Hit</b>, <b>Low</b> or <b>High</b>, and by how "
                         "much when the spotter said. A few seconds a stage, by keys or by touch; a stage with none "
                         "is simply not counted."),
                    note("Kept with the stage, beside the wind it was shot in and the holds sent (35.17).")),
                col(400, head("THE MATCH'S TRUING"),
                    note("The calls against their ranges: hits on the line, misses above and below. When they lean "
                         "one way and grow with the range, the station works out the velocity that fits them and "
                         "offers it, with the change, the count of calls and why in a line."),
                    note("<b>Keep</b> changes the rifle in Rifles, where it says it was trued and when; <b>Not "
                         "now</b> asks again after the next stage. Too few calls, or calls that scatter both ways, "
                         "offer nothing: a scatter is the wind or the shooter, not the velocity.")),
                col(400, head("GUIDED, AT ONE RANGE"),
                    note("As the Kestrel does it, the steps on the screen: a range where the velocity alone decides "
                         "the drop (supersonic, about 90% of the way to Mach 1.2), the drop to hold, then where the "
                         "group went. The answer is the velocity, with its change, to keep or not."),
                    note("Past that range the bullet's drag decides more than its speed: a second truing, of the "
                         "drag (the Kestrel's drop scale), is for a later ADR if the owner wants it.")), gap=40))


# ---- 35.17 ideas: the rifle's rounds, the match as shot, the squad's updates -----------------------------------------

def rifle_life_screen():
    lw = kit.RIFLE_LW
    rx, rw = X0 + lw + GAP, CW - lw - GAP
    head_ = page_title(X0, EDGE, "Rifles", f"14 kept • {kit.RIFLE} in use", w=lw)
    lst = kit.find_box(X0, 128, lw, "", "14")
    lst += "".join(kit.rifle_row(X0, 240 + i * 104, lw, 96, n, l, in_use=(i == 0), here=(i == 0))
                   for i, (n, l) in enumerate([(kit.RIFLE, "1,842 rounds • .22 LR"),
                                               ("6.5cm-140-24", "6.5 Creedmoor • 2 Dec")]))
    page = box(rx, 128, rw, 64, stacked([(kit.RIFLE, 32, "#fff"), ("trued 18 Dec, from a match's calls", CAP,
                                                                     CAPTION)], pad=0, gap=0))
    vw = (rw - GAP) // 2
    vals = [("Velocity", "312 m/s"), ("Zero", "50 m"), ("Rounds", "1,842"), ("Barrel", "61% of 3,000")]
    page += "".join(kit.edit_value(rx + (i % 2) * (vw + GAP), 208 + (i // 2) * 104, vw, 96, *v)
                    for i, v in enumerate(vals))
    page += kit.say_line(rx, 424, rw, "Rounds: each stage's count once it was on the rifle and its time ran out, "
                                      "and the rounds typed for practice.", h=96)
    page += card(rx, 544, rw, 96, centred("The log", BODY, sub="matches, practice, truing, by date",
                                          sub_colour=CAPTION))
    keys = [("a … z", "find"), ("↑ ↓", "rifles"), ("Tab", "its values")]
    return screen(rail("rifles") + head_ + lst + page + key_strip(X0, 656, CW, keys))


SHOT = [("1", "Log", "08:12", "1.6 / 2.4 from 3:00", "8 of 10"), ("2", "Rungs", "08:31", "2.0 / 3.0 from 3:00", "9 of 10"),
        ("3", "Prone", "08:55", "2.4 / 3.5 from 2:30", "6 of 10"), ("4", "Port holes", "09:20", "2.0 / 3.5 from 3:00",
                                                                     "7 of 10")]


def match_record_screen():
    head_ = back(X0, EDGE) + page_title(X0 + 96 + GAP, EDGE, "The match, as shot", "Rimfire PRS, round two • 4 of 10",
                                       w=CW - 96 - 2 * GAP - 300)
    save = card(X0 + CW - 300, EDGE, 300, 96, centred("Save", BODY, sub="to the card, to read at home",
                                                      sub_colour=CAPTION))
    cols = [("", 56), ("Stage", 260), ("Pulled", 140), ("Wind then, m/s", 360), ("Hits", 200)]
    hd = "".join(f'<div style="width:{w}px;flex:none;font-size:{CAP}px;color:{CAPTION}">{n}</div>' for n, w in cols)
    out = box(X0, 128, CW, 44, f'<div style="display:flex;height:100%;align-items:center;padding:0 20px">{hd}</div>')
    for i, r in enumerate(SHOT):
        cells = "".join(f'<div style="width:{w}px;flex:none;font-size:{BODY}px;'
                        f'color:{CAPTION if j == 0 else "#fff"}">{v}</div>' for j, (v, (_, w)) in enumerate(zip(r, cols)))
        out += card(X0, 176 + i * 104, CW, 96, f'<div style="display:flex;height:100%;align-items:center;'
                                              f'padding:0 20px">{cells}</div>', tap=False)
    out += kit.say_line(X0, 592, CW, "The stage open in full: its holds as sent, its calls, its wind beside them.")
    keys = [("↑ ↓", "stages"), ("Enter", "open one"), ("Esc", "the match")]
    return screen(rail("match") + head_ + save + out + key_strip(X0, 656, CW, keys))


def squad_update_screen():
    rx = X0 + SET_LW + GAP
    rw = CW - SET_LW - GAP

    def page(x, w):
        dev = lambda y, name, ver, old: box(x, y, w, 96, stacked([(name, BODY, "#fff"), (ver, CAP, CAPTION)], pad=4)
                                            ) if not old else box(x, y, w - 220, 96, stacked(
            [(name, BODY, "#fff"), (ver, CAP, CAPTION)], pad=4)) + f'<div style="position:absolute;left:{x + w - 200}px;' \
            f'top:{y + 30}px">{tag("older", CAP)}</div>'
        return (kit_page_head(x, w) +
                dev(208, "HUD-1234567", "1.9.0 • the newest", False) + dev(312, "HUD-2345678", "1.7.2", True) +
                dev(416, "HUD-3456789", "1.8.1", True) +
                action(x, 544, w, 96, "Update the two older", "from the station, no internet"))
    lst = "".join(list_row(X0, 128 + i * 104, SET_LW, 96, n, l, here=(n == "This station"))
                  for i, (n, l) in enumerate(SETTINGS))
    head_ = page_title(X0, EDGE, "Settings", "the station's own; the rifle's unit keeps its", w=CW)
    keys = [("Enter", "update them"), ("Esc", "back")]
    return screen(rail("settings") + head_ + lst + page(rx, rw) + key_strip(X0, 656, CW, keys))


def kit_page_head(x, w):
    return page_head(x, 128, w, "The squad's units", "units near the station, with its update to give")


B17_TITLE = "35.17 Ideas: the rifle's rounds, the match as shot, the squad's updates"
def B17():
    return (proposal(B17_TITLE, "Ideas not asked for, drawn so they can be judged: each from what the station "
                                "already knows. Each a small step on a page that exists.") +
            row(rifle_life_screen(), top=28) +
            row(col(1280, head("THE MATCH, AS SHOT"), match_record_screen()), top=32) +
            row(col(1280, head("THE SQUAD'S UNITS UPDATED FROM THE STATION"), squad_update_screen()), top=32) +
            row(col(400, head("ROUNDS AND THE BARREL"),
                    note("Each rifle counts its rounds from what it was sent: a stage's count once it was on the "
                         "rifle and its time ran out, practice's as typed. A barrel's life is typed once; the page says "
                         "how much is used. None of the calculators surveyed keeps either.")),
                col(400, head("THE MATCH AS SHOT"),
                    note("For each stage: when it was pulled, the wind then, its hits (35.15) and its calls (35.16), "
                         "beside the holds sent. Read at home to see which wind cost the hits; saved to the card. The "
                         "match's truing (35.16) reads the same record.")),
                col(400, head("THE SQUAD'S UPDATES, AND ALREADY THERE"),
                    note("At a range with no internet, the station serves the newest unit firmware it has to the "
                         "squad's units nearby, as the local update host does at home (ADR-015). Shown under This "
                         "station when one is older; each owner still installs on the unit."),
                    note("From the survey, already in the boards: aim into the wind (35.3), one wind for every target "
                         "on its own line (35.3), the average and the gust side by side (35.2), a dope card printed "
                         "(35.13).")), gap=40))


# ---- 35.18 The frame ---------------------------------------------------------------------------------------------------

# The frame's places, in px on the 1280 x 720 screen, fixed: 16 at the edges and between places.
RAIL_X, RAIL_W_ = 16, 208                # the rail: wide enough for an action's words at 32 px
ACTION_H, ACTIONS = 96, 4                # at most four actions, each the station's smallest button
STATUS_Y, STATUS_ROW, STATUS_ROWS = 464, 40, 6        # under the actions, to the bottom edge: 6 rows of 40
CONTENT_X, CONTENT_Y, CONTENT_W, CONTENT_H = 240, 16, 1024, 688
TITLE_H, BACK_W = 96, 96                 # the content's first line: Back, then the page's title
BODY_Y = CONTENT_Y + TITLE_H + 16        # under it, everything the page shows: 1024 x 576
BODY_H = CONTENT_Y + CONTENT_H - BODY_Y
TITLE_X, TITLE_W = CONTENT_X + BACK_W + 16, CONTENT_W - BACK_W - 16
assert 16 + ACTIONS * (ACTION_H + 16) == STATUS_Y and STATUS_Y + STATUS_ROWS * STATUS_ROW == 704
assert CONTENT_X == RAIL_X + RAIL_W_ + 16 and CONTENT_X + CONTENT_W == 1264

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
                ("Content", f"{CONTENT_W} × {BODY_H}", "Everything the page shows.")]
FIRST_PLACES = [("Title", f"{CONTENT_W} × {TITLE_H}", "The first page has no Back: its title takes the whole line."),
                ("Place 1 to 8", f"{(CONTENT_W - 48) // 4} × {(BODY_H - 16) // 2}",
                 "A place to go (a match, the weather, the rifles, settings): its icon and name at 32 px. A page "
                 "is at most three steps from here; one that sets a thing and goes back (Aim, North) a fourth.")]


def slot(x, y, w, h, words="", style=""):
    """A placeholder: a place in the frame, its name and size written in it."""
    return box(x, y, w, h, f'<div style="height:100%;display:flex;flex-direction:column;align-items:center;'
                           f'justify-content:center;font-size:{CAP}px;line-height:28px;color:{CAPTION}">{words}</div>',
               f"border:2px dashed #757575;border-radius:22px;box-sizing:border-box;{style}")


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
    return "".join(slot(RAIL_X, 704 - (i + 1) * STATUS_ROW, RAIL_W_, STATUS_ROW,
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
                  "background:#121214;border-radius:22px;box-shadow:0 8px 40px rgba(0,0,0,0.25)") +
              slot(x, y, w, D_TITLE_H, f"Title<br>{w} × {D_TITLE_H}") +
              slot(x, y + D_TITLE_H + D_PAD, w, D_DETAIL_H, f"What is lost<br>{w} × {D_DETAIL_H}") +
              slot(x, by, D_BUTTON_W, D_BUTTON_H, f"Cancel<br>{D_BUTTON_W} × {D_BUTTON_H}") +
              slot(x + D_BUTTON_W + D_PAD, by, D_BUTTON_W, D_BUTTON_H,
                   f'<span style="color:{kit.DANGER}">Confirm, red<br>{D_BUTTON_W} × {D_BUTTON_H}</span>',
                   f"border-color:{kit.DANGER}"))
    return screen(behind + dialog)


# ---- 35.18, typing: in place with the keyboard; a numpad or a keyboard over the page without it ----------------------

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

TYPING_PLACES = [("Field", f"{FIELD_W} × {FIELD_H}", "Any width, 96 high; its value at 36 px. Typed into: the pale "
                                                     "fill and a cursor; Enter keeps the value, Esc puts it back."),
                 ("Rail, while typing", f"{RAIL_W_} × {ACTION_H}", "What the content offers then: Keep, the "
                                                                   "main action, and Put back.")]
PAD_PLACES = [("Numpad", f"{PAD_W} × {PAD_H}", "Over the content, beside the field, which stays in view."),
              ("What is typed", f"{PAD_W - 32} × {PAD_HEAD}", "The field's name and its value so far, at 36 px."),
              ("Keys", f"{PAD_KEY} × {PAD_KEY}", "The digits, minus, the point and Delete."),
              ("Cancel", f"{PAD_KEY} × {PAD_KEY}", "Leaves the value as it was."),
              ("OK", f"{PAD_KEY} × {2 * PAD_KEY + PAD_GAP}", "Keeps the value.")]
KB_PLACES = [("Keyboard", f"{KB_W} × {KB_H}", "Over the page, most of the screen; it covers the field, so its top "
                                               "says which."),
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
    return box(x, y, w, h, "", "background:#121214;border-radius:22px;box-shadow:0 8px 40px rgba(0,0,0,0.25)")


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
    assert 16 <= ly and ly + h <= 704 and lx + DD_W <= 1264 and n >= 2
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
                           "background:#121214")
                      for i in range(CHOICES))
    sx = FIELD_X
    stepper = (slot(sx, STEP_Y, STEP_KEY, STEP_KEY, "−") +
               slot(sx + STEP_KEY + 16, STEP_Y, STEP_VALUE, 96, f"Value<br>{STEP_VALUE} × 96", "background:#121214") +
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
    return (proposal(B0F_TITLE, "The root of the tree, in 35.18's frame: the places, and no Back. The station starts "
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
    return "".join(box(RAIL_X + 4, 704 - (n - i) * STATUS_ROW + 2, RAIL_W_ - 4, 36, ln) for i, ln in enumerate(lines))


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
    return (proposal(B1_TITLE, "In 35.18's frame: a card a stage, how far its targets are and where it stands; the "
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


DOPE_COLS = [("Rifle", 120), ("Target", 140), ("Range", 180), ("Size, mil", 160), ("Drop, mil", 160), ("Wind, mil", 240)]
assert sum(w for _, w in DOPE_COLS) == TABLE_ROW_W


def dope_table(targets, pulled=()):
    """beyond: targets past the rifle's reach (no holds), a tag across their holds; a range of None: Range?"""
    """The stage's dope in 35.18's table: a header that stays, a row of 48 for each target, read, not tapped."""
    beyond = {t[0] for t in targets if t[1] and kit.holds_text(t[1]) is None}
    letters, _ = kit.rifle_rows([t for t in targets if t[0] not in pulled and t[0] not in beyond and t[1]])
    letters = iter(letters)
    cell = lambda w, inner: (f'<div style="flex:none;width:{w}px;padding-left:16px;box-sizing:border-box;'
                             f'white-space:nowrap">{inner}</div>')
    head_ = "".join(cell(w, n) for n, w in DOPE_COLS)
    out = [box(CONTENT_X, BODY_Y, TABLE_ROW_W, TABLE_HEAD_H,
               f'<div style="height:100%;display:flex;align-items:center;font-size:{CAP}px;color:{CAPTION}">{head_}</div>')]
    if len(targets) > TABLE_ROWS:
        out.append(scroll_bar(CONTENT_X + CONTENT_W - SCROLL_W, BODY_Y + TABLE_HEAD_H + 8, TABLE_ROWS * TABLE_ROW_H,
                              0.0, TABLE_ROWS / len(targets)))
    for i, (tid, r, size_mm) in enumerate(targets[:TABLE_ROWS]):
        if tid in beyond or not r:
            cells = (cell(120, "") + cell(140, f'<span style="font-size:{VALUE}px">{tid}</span>') +
                     (cell(180, f'<span style="font-size:{BODY}px">{r} m</span>') + cell(160, "") +
                      cell(400, tag(f"Beyond {kit.RIFLE}", CAP)) if r else cell(180, tag("Range?", CAP))))
            out.append(box(CONTENT_X, BODY_Y + TABLE_HEAD_H + 8 + i * TABLE_ROW_H, TABLE_ROW_W, TABLE_ROW_H,
                           f'<div style="height:100%;display:flex;align-items:center;line-height:44px">{cells}</div>',
                           "border-bottom:2px solid #424242;box-sizing:border-box"))
            continue
        if tid in pulled:
            cells = (cell(120, f'<span style="font-size:{VALUE}px;color:{CAPTION}">–</span>') +
                     cell(140, f'<span style="font-size:{VALUE}px;color:{CAPTION}"><s>{tid}</s></span>') +
                     cell(180, f'<span style="font-size:{BODY}px;color:{CAPTION}"><s>{r} m</s></span>') +
                     cell(560, tag("Pulled at the match", CAP)))
            out.append(box(CONTENT_X, BODY_Y + TABLE_HEAD_H + 8 + i * TABLE_ROW_H, TABLE_ROW_W, TABLE_ROW_H,
                           f'<div style="height:100%;display:flex;align-items:center;line-height:44px">{cells}</div>',
                           "border-bottom:2px solid #424242;box-sizing:border-box"))
            continue
        e, w_, g = kit.holds_text(r)
        vals = [(next(letters), VALUE, "#fff"), (tid, VALUE, "#fff"), (f"{r} m", BODY, "#fff"),
                (f"{kit.mil(size_mm, r):.2f}", BODY, CAPTION), (e, VALUE, "#fff"),
                (f'{w_}<span style="font-size:{CAP}px;color:{CAPTION}"> /{g}</span>', VALUE, "#fff")]
        cells = "".join(cell(w, f'<span style="font-size:{sz}px;color:{c}">{v}</span>')
                        for (_, w), (v, sz, c) in zip(DOPE_COLS, vals))
        out.append(box(CONTENT_X, BODY_Y + TABLE_HEAD_H + 8 + i * TABLE_ROW_H, TABLE_ROW_W, TABLE_ROW_H,
                       f'<div style="height:100%;display:flex;align-items:center;line-height:44px">{cells}</div>',
                       "border-bottom:2px solid #424242;box-sizing:border-box"))
    return "".join(out)


RING = f"outline:4px solid {ORANGE};outline-offset:4px;border-radius:22px"


def stage_framed(state="send", targets=kit.PORT, name="Stage 4 • Port holes", ring=False, rifle="quiet", battery=82,
                 extra="", table=True):
    """The stage's page: the step to the rifle the main action, then what else the stage offers; the dope's table."""
    others = [("How to shoot", "no plan yet"), ("Targets", "range, aim"), ("Change", "the stage")]
    others = [o for o in others if not (state == "change" and o[0] == "Change")]
    acts = "".join(card(RAIL_X, 16 + (i + 1) * 112, RAIL_W_, 96, centred(w, BODY, sub=sub, sub_colour=CAPTION))
                   for i, (w, sub) in enumerate(others))
    focus = box(RAIL_X, 16, RAIL_W_, 96, "", RING) if ring else ""
    return screen(rail_send(RAIL_X, 16, state) + focus + acts + status_lines3(rifle=rifle, battery=battery) +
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
    return (proposal(B2_TITLE, "In 35.18's frame: the stage's dope in a table, the step to the rifle the main "
                               "action, the matchbook's Targets and Change beside it.") +
            row(stage_framed(), top=28) +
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
    return "".join(box(RAIL_X + 4, 704 - (n - i) * STATUS_ROW + 2, RAIL_W_ - 4, 36, ln) for i, ln in enumerate(lines))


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
        px = 1264 - PAD_W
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
    return (proposal(B3_TITLE, "In 35.18's frame: the targets a list, the open one's direction, holds and the stage "
                               "from above beside it; the wind the list's last row; aiming and north pages of their own.") +
            row(col(1280, frame_label("THE TARGETS, A RANGE TYPED IN THE OPEN ROW"), targets_framed()), top=28) +
            row(col(1280, frame_label("THE WIND ROW OPEN"), wind_framed()), top=48) +
            row(col(1280, frame_label("AIMING"), aim_framed()), top=48) +
            row(col(1280, frame_label("NORTH"), north_framed()), top=48) +
            row(col(1280, frame_label("BEFORE NORTH IS SET"), aim_framed(north=False)), top=48) +
            row(col(1280, frame_label("THE KEYBOARD NOT ANSWERING: THE NUMPAD OVER THE DETAIL"),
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
    acts = [("Use this rifle", "", True), ("Add a rifle", "", False), ("Edit", "this rifle", False),
            ("Removed", "2 rifles", False)]
    return screen(rail_actions(acts) + status_lines3() + title_of("Rifles") + find + rows + detail)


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
    return (proposal(B4_TITLE, "In 35.18's frame: the weather's source and values, the wind of the last ten minutes and "
                               "the wind in use; a wind meter is a link of its own.") +
            row(col(1280, frame_label("FROM A KESTREL: A READING NOW AND THEN"), weather_framed()), top=28) +
            row(col(1280, frame_label("FROM A WIND METER: EVERY SECOND"), weather_framed(meter=True)), top=48))


B5_TITLE = "35.5 Rifles"
def B5():
    return (proposal(B5_TITLE, "In 35.18's frame: the rifles a list found by typing, the open one's values beside it, "
                               "read only; a rifle is changed on its own page.") +
            row(rifles_framed(), top=28) +
            row(col(1280, frame_label("REMOVED RIFLES"), removed_framed()), top=48))


B6_TITLE = "35.6 Loading a match"
def B6():
    return (proposal(B6_TITLE, "In 35.18's frame: the matches on the card a list, the open one's checks beside it.") +
            row(load_framed(), top=28))


B7_TITLE = "35.7 Changing a stage at the match"
def B7():
    return (proposal(B7_TITLE, "In 35.18's frame: a target pulled, its shots moved, why; then the stage, Send again.") +
            row(col(1280, frame_label("CHANGING IT"), change_framed()), top=28) +
            row(col(1280, frame_label("AFTER THE CHANGE"), changed_framed()), top=48))


# ---- 35.8 to 35.11 redrawn in 35.18's frame -----------------------------------------------------------------------------

KEY_PARTS = [("Enter", "the rail's first", "The main action; in a field, keeps the value and goes to the next."),
             ("Esc", "the title line", "Back; in a field, puts the value back; in a dialog, Cancel."),
             ("Tab", "rail, content", "From the rail to the content and back."),
             ("↑ ↓ ← →", "the content", "Rows, cards and choices; ← → step a choice, or the wind's clock."),
             ("0–9 − . +", "a field", "Type into the open field; − and + step a stepper."),
             ("a–z", "a list", "Find in the list."),
             ("M W R S", "anywhere", "The match, Weather, Rifles, Settings: the first page's places.")]

B8_TITLE = "35.8 The keys"
def B8():
    return (proposal(B8_TITLE, "The keyboard, its keys by what they do in 35.18's frame; while keys are pressed, the "
                               "ring shows where they act.") +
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
    return (proposal(B9_TITLE, "In 35.18's frame, from match files made to break it: more than a page holds scrolls, "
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
    return (proposal(B10_TITLE, "In 35.18's frame: the three ways a list, the one picked open and ticked; each shot "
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
    return (proposal(B11_TITLE, "One look for each state, at 35.18's sizes, and motion only where it tells something "
                                "that would otherwise be missed.") +
            row(looks_row(), top=28) + row(motion_framed(), top=32))


def frame_label(words):
    return (f'<div style="font:600 15px/20px Inter,sans-serif;color:#55555a;letter-spacing:.04em;margin-bottom:12px">'
            f'{words}</div>')


B18_TITLE = "35.18 The frames"
def B18():
    return (proposal(B18_TITLE, "Two parts: the rail, a main action and up to three more, and six lines of status; "
                                "the content, a line for Back and the title, then everything else. Sizes in px on "
                                "the 1280 × 720 screen.") +
            row(col(1280, frame_label("A PAGE"), frame_screen()), top=28) + row(places_table(), top=20) +
            row(col(1280, frame_label("THE FIRST PAGE: PLACES TO GO"), first_page_screen()), top=48) +
            row(places_rows(FIRST_PLACES), top=20) +
            row(col(1280, frame_label("A QUESTION: THE CONTENT IS THE QUESTION, THE RAIL ITS ANSWERS"),
                    question_screen()), top=48) + row(question_table(), top=20) +
            row(col(1280, frame_label("AN ACTION THAT CAN'T BE UNDONE: A DIALOG OVER THE PAGE"), dialog_screen()),
                top=48) + row(places_rows(DIALOG_PLACES), top=20) +
            row(col(1280, frame_label("TYPING, THE KEYBOARD THERE: IN PLACE"), in_place_screen()), top=48) +
            row(places_rows(TYPING_PLACES), top=20) +
            row(col(1280, frame_label("A NUMBER, NO KEYBOARD: A NUMPAD OVER THE PAGE"), numpad_screen()), top=48) +
            row(places_rows(PAD_PLACES), top=20) +
            row(col(1280, frame_label("WORDS, NO KEYBOARD: A KEYBOARD OVER THE PAGE"), keyboard_screen()), top=48) +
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


BOARDS = [("35.0_station_first", "StationFirst", B0F_TITLE, B0F),
          ("35.1_station_match", "StationMatch", B1_TITLE, B1),
          ("35.2_station_stage", "StationStage", B2_TITLE, B2),
          ("35.3_station_ranges", "StationRanges", B3_TITLE, B3),
          ("35.4_station_weather", "StationWeather", B4_TITLE, B4),
          ("35.5_station_rifles", "StationRifles", B5_TITLE, B5),
          ("35.6_station_load", "StationLoad", B6_TITLE, B6),
          ("35.7_station_change", "StationChange", B7_TITLE, B7),
          ("35.8_station_keys", "StationKeys", B8_TITLE, B8),
          ("35.9_station_extremes", "StationExtremes", B9_TITLE, B9),
          ("35.10_station_plan", "StationPlan", B10_TITLE, B10),
          ("35.11_station_motion", "StationMotion", B11_TITLE, B11),
          ("35.12_station_settings", "StationSettings", B12_TITLE, B12),
          ("35.13_station_practice", "StationPractice", B13_TITLE, B13),
          ("35.14_station_ipsc", "StationIpsc", B14_TITLE, B14),
          ("35.15_station_timer", "StationTimer", B15_TITLE, B15),
          ("35.16_station_truing", "StationTruing", B16_TITLE, B16),
          ("35.17_station_ideas", "StationIdeas", B17_TITLE, B17),
          ("35.18_station_frame", "StationFrame", B18_TITLE, B18)]
