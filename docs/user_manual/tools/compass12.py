from parts import *

TITLE = "The three moves"
FILE = "12_compass_the_moves"


def pills(states):
    colours = {"done": "#ff9800", "now": "#fff", "todo": "#424242"}
    return ('<div style="display:flex;gap:8px">' +
            "".join(f'<span style="width:40px;height:8px;border-radius:4px;background:{colours[s]}"></span>'
                    for s in states) + '</div>')


ROLL = portrait("Upside down", "1 of 3", pills(["now", "todo", "todo"]) + ring(0.45, "#bdbdbd", "roll"),
                "Like a steering wheel, and back. It beeps when done.", [("Cancel", "no")])
TIP = portrait("Tip it over", "2 of 3", pills(["done", "now", "todo"]) + ring(0.8, "#bdbdbd", "tip"),
               "Top away from you, over, and back. It beeps when done.", [("Cancel", "no")])
TURN = portrait("Turn it away", "3 of 3", pills(["done", "done", "now"]) + ring(0.2, "#bdbdbd", "turn"),
                "Like a door, to face away, and back. It beeps when done.", [("Cancel", "no")])
AGAIN = portrait("Upside down", "Again, slower", pills(["now", "todo", "todo"]) + ring(0.0, "#bdbdbd", "roll"),
                 "The compass is still settling. The same three moves.", [("Cancel", "no")],
                 caption_colour="#ffb74d")


def manual(n, kind, title, text):
    return (f'<div style="flex:1;background:#202023;border-radius:14px;padding:22px 24px;display:flex;gap:22px;'
            f'align-items:center">{glyph(kind, 150)}<div><div style="font-size:13px;font-weight:600;color:#8e8e93;'
            f'letter-spacing:.5px">MOVE {n}</div><div style="font-size:22px;font-weight:600;margin:4px 0 6px">{title}</div>'
            f'<div style="font-size:15px;line-height:22px;color:#c8c8cc">{text}</div></div></div>')


INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">The BNO085's maker asks for the device turned about 180 degrees and back about each of its three axes, about 2 seconds each. Held upright in front of you, screen towards you, those three turns are a steering wheel, tipping it over, and a door. The unit sees each one with its gyroscope and moves on by itself: no taps between moves.</p>

<div style="display:grid;grid-template-columns:280px 280px 280px 280px;column-gap:36px;margin-top:32px">
<div>
<div class="h">MOVE 1 · TURNING</div>
{ROLL}
<p class="note"><b>The ring is how far it has turned</b>, grey as the factory routine's turn gauge: full at 180 degrees. Back to the start, one beep, and the next move shows.</p>
</div>
<div>
<div class="h">MOVE 2 · NEARLY OVER</div>
{TIP}
<p class="note">The bar at the top: orange for a move done, white for this one. The screen faces away for half of moves 2 and 3, so <b>the beep, not the screen, says a move is done.</b></p>
</div>
<div>
<div class="h">MOVE 3 · STARTING</div>
{TURN}
<p class="note">After move 3: board 13's Pass, or, if the compass has not settled yet, the moves again.</p>
</div>
<div>
<div class="h">IF IT HAS NOT SETTLED</div>
{AGAIN}
<p class="note">The three moves once more, the caption saying why. <b>Three rounds at most</b>, then board 13's <b>Did not settle</b>. How many rounds a good place needs is step 1's to measure.</p>
</div>
</div>

<div style="margin-top:44px">
<div class="h">THE MOVES (FOR THE MANUAL)</div>
<div style="display:flex;gap:20px;width:1264px">
{manual(1, "roll", "Upside down", "Hold it upright, screen towards you. Turn it like a steering wheel until it is upside down, then back. About 2 seconds.")}
{manual(2, "tip", "Tip it over", "Tip the top away from you, over until it is upside down and facing away, then back. About 2 seconds.")}
{manual(3, "turn", "Turn it away", "Turn it like a door until the screen faces away from you, then back. About 2 seconds.")}
</div>
</div>

<div style="margin-top:44px;display:flex;gap:36px">
<div style="width:614px">
<div class="h">THE BEEPS: ONLY BETWEEN MOVES</div>
<p class="note" style="margin-top:0">The beeper adds about 0.85 µT along the screen's normal while it sounds (measured, ADR-025 progress), enough to move a bearing by 2 to 2.5 degrees and to disturb the fit. So the routine beeps only once a move is over and the unit is back where it started, and the sensor's fit is not read during a beep. One short beep per move, one at the still step, as the factory routine.</p>
</div>
<div style="width:614px">
<div class="h">WHAT SHOWS, WHAT DOES NOT</div>
<p class="note" style="margin-top:0">No field in µT and no sensor status on these screens: they change while it settles and mean nothing to read mid-turn. The unit keeps them, and the result (board 13) shows the field and the accuracy reached. A move done too fast still counts once it reaches the far side and comes back; whether a fast move fits as well is for step 1.</p>
</div>
</div>
"""
