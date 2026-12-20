"""ADR-035's proposal boards: the station's pages the owner asked to see mapped (2026-12-18), drawn with the same kit
as the agreed boards (station_boards.py) and marked as proposals until the owner approves them.

Drawn by station_boards.py, which lists these boards after its own; not run by itself."""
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


def dope_table(x, y, w, h, ranges):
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
    table = dope_table(X0 + lw + GAP, 128, CW - lw - GAP, 512, list(range(50, 301, 25)))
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


# ---- 35.18 The first screen, in one frame ------------------------------------------------------------------------------
# The owner on the first draw (2026-12-20): the frame looks good, but no key line (wordy); no words beside an icon that
# says it; one corner for every button, as the cards'.

RADIUS = 22                              # every button, card and field: one corner
F_RAIL = 112                             # the rail, icons only
FX0 = EDGE + F_RAIL + GAP                # the content's left edge on this frame
FCW = kit.W - FX0 - EDGE
TITLE_Y, BAND_Y, PAGE_Y = EDGE, 128, 192
NEXT_W = 240


def icon(body, size=32, vb=24):
    return (f'<svg width="{size}" height="{size}" viewBox="0 0 {vb} {vb}" aria-hidden="true" '
            f'style="display:inline-block;vertical-align:middle;flex:none">{body}</svg>')


def glyph(kind, c=ORANGE):
    """The frame's own icons, drawn as the rail's: one stroke, the accent colour."""
    s = f'fill="none" stroke="{c}" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"'
    return {
        "unit": f'<path d="M0.5 12 L8 11 L13 11 L13 11.7 L23.5 11.7 L23.5 13 L13 13 L12 14.5 L9.5 14.5 L8 16 '
                f'L3 19.5 L0.5 19.5 Z" fill="{c}"></path><rect x="7" y="7" width="8.5" height="2.6" rx="1.3" '
                f'fill="{c}"></rect><path d="M9 9.5 L9 11 M13.5 9.5 L13.5 11" stroke="{c}" stroke-width="1.6"></path>',
        "kestrel": f'<circle cx="12" cy="6" r="4" {s}></circle><rect x="7" y="11" width="10" height="12" rx="2" {s}>'
                   f'</rect><path d="M10 15 L14 15" {s}></path>',
        "air": f'<path d="M10 3.5 Q10 2 12 2 Q14 2 14 3.5 L14 14 Q17 16 15.5 19.5 Q14 22 12 22 Q10 22 8.5 19.5 '
               f'Q7 16 10 14 Z" {s}></path><circle cx="12" cy="18" r="2" fill="{c}"></circle>',
        "go": f'<path d="M4 12 L19 12 M13 6 L19 12 L13 18" fill="none" stroke="#fffffe" stroke-width="3" '
              f'stroke-linecap="round" stroke-linejoin="round"></path>',
        "load": f'<path d="M2.5 6 L2.5 19.5 L21.5 19.5 L21.5 8.5 L11 8.5 L9 6 Z" {s}></path>'
                f'<path d="M12 17 L12 11 M9 13.5 L12 10.5 L15 13.5" {s}></path>',
        "sent": f'<path d="M2.5 11 L21 3 L14 21 L11 13.5 Z M11 13.5 L21 3" {s}></path>',
        "bin": f'<path d="M4 6.5 L20 6.5 M9 6.5 L9 4 L15 4 L15 6.5 M6 6.5 L7 21 L17 21 L18 6.5" fill="none" '
               f'stroke="#fffffe" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"></path>',
    }[kind]


def button(x, y, w, h, inner, bg=kit.GREY):
    """An action: the same corner as a card; what it does is its verb or its icon."""
    return card(x, y, w, h, f'<div style="height:100%;display:flex;align-items:center;justify-content:center;gap:12px;'
                            f'font-size:{BODY}px;color:{kit.ON if bg != kit.GREY else "#fff"}">{inner}</div>', bg)


def field(x, y, w, h, value, unit=""):
    """A value to type or pick: white with an edge."""
    return box(x, y, w, h, f'<div style="height:100%;display:flex;align-items:center;padding:0 20px;font-size:{VALUE}px">'
                           f'{value}<span style="font-size:{BODY}px;color:{CAPTION};margin-left:8px">{unit}</span></div>',
               f"background:#121214;border:2px solid #757575;border-radius:{RADIUS}px;box-sizing:border-box")


def link_icon(kind, state):
    """A link: its device's icon, its state by colour and shape as on 35.11 (grey slashed, orange, green with waves)."""
    c = {"off": kit.OFF, "quiet": ORANGE, "live": kit.LIVE}[state]
    body = glyph(kind, c)
    if state == "off":
        body += f'<path d="M3 3 L21 21" stroke="{c}" stroke-width="2.6" stroke-linecap="round"></path>'
    waves = (f'<svg width="14" height="26" viewBox="0 0 14 26" aria-hidden="true" style="display:block">'
             f'<path d="M2 8 Q6 13 2 18 M7 5 Q13 13 7 21" fill="none" stroke="{c}" stroke-width="2.4" '
             f'stroke-linecap="round"></path></svg>' if state == "live" else '<div style="width:14px"></div>')
    return (f'<div style="display:flex;align-items:center;justify-content:center;gap:4px;height:44px">'
            f'{icon(body, 44 if kind == "unit" else 36)}{waves}</div>')


def frame_rail(current, battery=82):
    """The four parts by their icons alone; under them the rifle's unit and the Kestrel by theirs, and the battery."""
    out = [card(EDGE, EDGE + i * (F_RAIL + GAP), F_RAIL, F_RAIL,
                f'<div style="height:100%;display:flex;align-items:center;justify-content:center">'
                f'{kit._svg(48, kit.rail_icon(kind))}</div>', CURRENT if kind == current else kit.GREY)
           for i, (kind, _) in enumerate(kit.RAIL)]
    status = (link_icon("unit", "quiet") + link_icon("kestrel", "live") +
              f'<div style="display:flex;align-items:center;justify-content:center;gap:6px;height:44px">'
              f'{kit._svg(26, kit.rail_icon("battery"))}<span style="font-size:{CAP}px">{battery}%</span></div>')
    return "".join(out) + box(EDGE, 704 - 3 * 44, F_RAIL, 3 * 44, status)


def worked_out_with(x, y, w):
    """What the holds on this page come from, read only: each by the icon of the part it is changed in."""
    item = lambda ic, val: (f'<span style="display:inline-flex;align-items:center;gap:10px;margin-right:40px">'
                            f'{icon(ic, 32)}<span style="font-size:{BODY}px">{val}</span></span>')
    words = (item(kit.rail_icon("rifles"), kit.RIFLE) +
             item(kit.rail_icon("weather"), f"{kit.WIND[0]:.1f} / {kit.WIND[1]:.1f} m/s from {kit.WIND[2]}°") +
             item(glyph("air"), "9.0 °C &nbsp;1004.6 hPa"))
    return box(x, y, w, 48, f'<div style="height:100%;display:flex;align-items:center;white-space:nowrap">{words}</div>')


def frame_state(state, time):
    """Where a stage stands, said only when it is not simply ready to send."""
    if state == "sent":
        return (f'<span style="display:inline-flex;align-items:center;gap:8px;font-size:{CAP}px;color:{CAPTION}">'
                f'{icon(glyph("sent", CAPTION), 28)}{time}</span>')
    on = f'<span style="display:inline-flex;align-items:center;gap:6px">{kit.CHECK}{icon(glyph("unit"), 48)}</span>'
    if state == "again":
        return f'<div>{on}</div><div>{tag("Send again", CAP)}</div>'
    if state == "on":
        return on
    if state == "find":
        return tag("Ranges?")
    return ""


def frame_stage_card(x, y, w, h, s, far, step, strip=True):
    """A place to go: a grey card showing what is behind it (the stage's page)."""
    n, name, ranges, state, time = s
    quiet = state == "sent"
    line = (f'<div style="flex:1;display:flex;align-items:center">{kit.range_strip(w - 28, ranges, far, step)}</div>'
            if strip else '<div style="flex:1"></div>')
    inner = (f'<div style="height:100%;display:flex;flex-direction:column;padding:12px 12px 12px 16px;'
             f'box-sizing:border-box;{"opacity:0.62;" if quiet else ""}">'
             f'<div style="font-size:{BODY}px;line-height:34px;max-height:68px;overflow:hidden">'
             f'<span style="color:{CAPTION}">{n}</span>&nbsp; {name}</div>{line}'
             f'<div style="flex:none;min-height:44px;display:flex;flex-direction:column;justify-content:center;align-items:flex-start;'
             f'gap:6px;white-space:nowrap">'
             f'{frame_state(state, time)}</div></div>')
    return card(x, y, w, h, inner)


def first_screen():
    """What the station shows when it starts: the Match part's first page, with the match in use."""
    head_ = page_title(FX0, TITLE_Y, "Rimfire PRS, round two", "10 stages • 106 rounds", w=FCW - NEXT_W - 96 - 3 * GAP)
    seats = (button(FX0 + FCW - NEXT_W - GAP - 96, TITLE_Y, 96, 96, icon(glyph("load"), 44)) +
             button(FX0 + FCW - NEXT_W, TITLE_Y, NEXT_W, 96, f'Stage 4{icon(glyph("go"), 36)}', bg=kit.MAIN))
    far, step = kit.scale_end(max(r for s in kit.STAGES for r in s[2] if r))
    cw, ch = (FCW - 4 * GAP) // 5, (kit.H - EDGE - PAGE_Y - GAP) // 2
    grid = "".join(frame_stage_card(FX0 + (i % 5) * (cw + GAP), PAGE_Y + (i // 5) * (ch + GAP), cw, ch, s, far, step)
                   for i, s in enumerate(kit.STAGES))
    return screen(frame_rail("match") + head_ + seats + worked_out_with(FX0, BAND_Y, FCW) + grid)


W_, H_ = kit.W, kit.H


def zone_map():
    """The frame at half size: each zone and the one job it has."""
    s = 0.5
    z = lambda x, y, w, h, fill, words, style="": (
        f'<div style="position:absolute;left:{x * s}px;top:{y * s}px;width:{w * s}px;height:{h * s}px;'
        f'background:{fill};border-radius:{RADIUS * s}px;box-sizing:border-box;padding:4px 10px;font:500 17px/21px '
        f'Inter,sans-serif;color:#161616;{style}">{words}</div>')
    seat = lambda x, w, fill, words, c="#161616": (
        f'<div style="position:absolute;left:{x * s}px;top:{(TITLE_Y + 12) * s}px;width:{w * s}px;height:{72 * s}px;'
        f'border-radius:{RADIUS * s}px;background:{fill};font:500 15px/{72 * s}px Inter,sans-serif;color:{c};'
        f'text-align:center">{words}</div>')
    out = [z(EDGE, EDGE, F_RAIL, H_ - 2 * EDGE, "#e2e2df", "<b>1</b>"),
           z(FX0, TITLE_Y, FCW, 96, "#ecece8", "<b>2</b>&nbsp; Back · the page's name"),
           seat(FX0 + FCW - NEXT_W - GAP - 96, 96, "#e2e2df", "act"),
           seat(FX0 + FCW - NEXT_W, NEXT_W, "#d84f00", "the next step", "#fff"),
           z(FX0, BAND_Y, FCW, 48, "transparent", "<b>3</b>&nbsp; Worked out with: the rifle, the wind, the air",
             "border:2px dashed #9a9a96;padding-top:1px"),
           z(FX0, PAGE_Y, FCW, H_ - EDGE - PAGE_Y, "#f9f9f7", "<b>4</b> The page: one of five kinds",
             "border:2px solid #c4c4c0")]
    return (f'<div style="position:relative;width:{W_ * s}px;height:{H_ * s}px;background:#f4f4f1;border-radius:6px;'
            f'box-shadow:0 0 0 3px #c8c8cc">{"".join(out)}</div>')


def roles_strip():
    """The four roles at the station's real size, each with its one look."""
    cap = lambda x, y, w, words: box(x, y, w, 40, f'<div style="font-size:{CAP}px;line-height:30px;color:{CAPTION}">'
                                                  f'{words}</div>')
    name = lambda x, words: box(x, 20, 300, 40, f'<div style="font-size:{BODY}px;line-height:38px">{words}</div>')
    xs = [24, 330, 640, 1000]
    out = [name(xs[0], "Information"), name(xs[1], "A place to go"), name(xs[2], "An action"), name(xs[3], "A value")]
    out.append(box(xs[0], 76, 290, 140, f'<div style="height:100%;display:flex;flex-direction:column;'
                                        f'justify-content:center;gap:8px;font-size:{BODY}px">'
                                        f'<div style="display:flex;align-items:center;gap:10px">'
                                        f'{icon(kit.rail_icon("weather"), 32)}2.0 / 3.5 m/s</div>'
                                        f'<div style="padding-left:42px">from 290°</div></div>'))
    out.append(cap(xs[0], 232, 290, "Read only: no fill, no edge."))
    out.append(frame_stage_card(xs[1], 76, 272, 140, kit.STAGES[2], 300, 100, strip=False))
    out.append(cap(xs[1], 232, 280, "Opens a page: shows what is behind it."))
    out.append(button(xs[2], 76, 96, 96, icon(glyph("load"), 44)) +
               button(xs[2] + 112, 76, 128, 96, "Send", bg=kit.MAIN) +
               button(xs[2] + 256, 76, 96, 96, icon(glyph("bin"), 40), bg=kit.DANGER))
    out.append(cap(xs[2], 232, 340, "Does: grey; orange, the next step (Enter); red, can't be undone."))
    out.append(box(xs[3], 76, 250, 30, f'<div style="font-size:{CAP}px;color:{CAPTION}">Pressure</div>'))
    out.append(field(xs[3], 112, 256, 96, "1004.6", "hPa"))
    out.append(cap(xs[3], 232, 256, "Typed or picked: white, with an edge."))
    return kit.themed(f'<div style="position:relative;width:1280px;height:320px;background:#000;color:#fff;'
                      f'border-radius:6px;box-shadow:0 0 0 3px #c8c8cc;font-family:{kit.FONT},sans-serif;'
                      f'font-weight:500">{"".join(out)}</div>')


B18_TITLE = "35.18 The first screen, in one frame"
def B18():
    return (proposal(B18_TITLE, "What the station shows when it starts: the match in use, on a frame where each zone "
                                "has one job and each role one look, as CarPlay builds every screen from a few "
                                "templates.") +
            row(first_screen(), top=28) +
            row(col(640, head("THE FRAME: ONE ZONE, ONE JOB"), zone_map()),
                col(600, head("THE ZONES, ON EVERY PAGE"),
                    note("<b>1 The rail:</b> the four parts by their icons; under them the rifle's unit, the Kestrel "
                         "and the battery. Always there."),
                    note("<b>2 The title bar:</b> Back, only under a part's first page; the page's name. In the "
                         "trailing corner at most one grey action, then the orange next step, which is Enter. Never a "
                         "value, a choice or a field."),
                    note("<b>3 Worked out with:</b> the rifle, the wind and the air the holds come from, each by the "
                         "icon of the part where it is changed. Read only, on every page that shows holds."),
                    note("<b>4 The page:</b> one of five kinds, laid out the same wherever it is used: cards in a "
                         "grid (the match), a table with its words (a stage), a list with the open one beside it "
                         "(rifles, matches, settings), a form (weather, a rifle's values), a picture with its "
                         "values (targets, wind)."),
                    note("A short step (aim, the keypad, a question before what can't be undone) is a sheet over the "
                         "page. Pages go three deep at most: a part, an item, one page under it.")),
                top=40, gap=40) +
            row(col(1280, head("FOUR ROLES, FOUR LOOKS"), roles_strip()), top=40) +
            row(col(400, head("FROM CARPLAY"),
                    note("The car keeps a strip of its own (time, signal, apps); an app fills the rest. Every app "
                         "screen is one of about twelve templates: the app picks one and fills it, the car draws it, "
                         "so a list or a grid looks the same in every app."),
                    note("A navigation bar on top: up to two buttons leading, the title, up to two trailing. Actions "
                         "live there or in a footer, never in the content. Its rail and tab bar are icons."),
                    note("Lists of 12 at most in some cars, grids of 8, two to five templates deep; a modal sheet "
                         "for a short choice. A map carries no buttons: they sit in fixed places over it.")),
                col(400, head("WHAT MIXED THE ROLES"),
                    note("One grey card did six jobs on 35.1 to 35.6: a button, a place to go, a row read and never "
                         "pressed (the dope), a typed value, a search field, a choice."),
                    note("The top right held the main action, a second action, a choice or a field; on two pages "
                         "the main action sat at the bottom. Back named nothing, and titles named their parent on "
                         "one page and not another."),
                    note("Words said again what an icon or the screen already said: the key line, the rail's "
                         "names, Drops ready on most stages.")),
                col(400, head("WHAT CHANGES FROM 35.1"),
                    note("<b>Stage 4 →</b> in orange, top right: the next step, which is Enter, now a target for a "
                         "finger too. Load a match is its icon, grey."),
                    note("The rifle, the wind and the air on their own line, by icon; the match's line says only the "
                         "match. No key line: the page reaches the bottom."),
                    note("A stage says where it stands only when it is not simply ready: sent (its time), on the "
                         "rifle (a tick and the rifle), or a tag. The rail is icons alone, 56 px narrower."),
                    note("Every button, card and field has the cards' corner. Kept: the sizes, the pale fill, the "
                         "tick, the tag, the ring and red.")),
                top=40, gap=40))


BOARDS = [("35.12_station_settings", "StationSettings", B12_TITLE, B12),
          ("35.13_station_practice", "StationPractice", B13_TITLE, B13),
          ("35.14_station_ipsc", "StationIpsc", B14_TITLE, B14),
          ("35.15_station_timer", "StationTimer", B15_TITLE, B15),
          ("35.16_station_truing", "StationTruing", B16_TITLE, B16),
          ("35.17_station_ideas", "StationIdeas", B17_TITLE, B17),
          ("35.18_station_frame", "StationFrame", B18_TITLE, B18)]
