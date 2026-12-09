from parts import *

TITLE = "The three moves"
FILE = "2.3_compass_moves"


def pills(states):
    colours = {"done": "#ff9800", "now": "#fff", "todo": "#424242"}
    return ('<div style="display:flex;gap:8px">' +
            "".join(f'<span style="width:40px;height:8px;border-radius:4px;background:{colours[s]}"></span>'
                    for s in states) + '</div>')


ROLL = portrait("Steering wheel", "1 of 3", pills(["now", "todo", "todo"]) + ring(0.15, "#ff9800", "roll"),
                "All the way round, like a steering wheel. It beeps when done.", [("Cancel", "no")])
TIP = portrait("Somersault", "2 of 3", pills(["done", "now", "todo"]) + ring(0.5, "#ff9800", "tip"),
               "Top away, all the way over and round. It beeps when done.", [("Cancel", "no")])
TURN = portrait("Revolving door", "3 of 3", pills(["done", "done", "now"]) + ring(0.9, "#ff9800", "turn"),
                "All the way round, like a revolving door. It beeps when done.", [("Cancel", "no")])


def manual(n, kind, title, text):
    return (f'<div style="flex:1;background:#202023;border-radius:14px;padding:22px 24px;display:flex;gap:22px;'
            f'align-items:center">{glyph(kind, 150)}<div><div style="font-size:13px;font-weight:600;color:#8e8e93;'
            f'letter-spacing:.5px">MOVE {n}</div><div style="font-size:22px;font-weight:600;margin:4px 0 6px">{title}</div>'
            f'<div style="font-size:15px;line-height:22px;color:#c8c8cc">{text}</div></div></div>')


INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">Three full turns, each all the way round in about 3 seconds, so the screen faces you again at the end of each. Held upright in front of you, screen towards you: a steering wheel, a somersault and a revolving door. The unit sees each turn and moves on by itself: no taps between moves.</p>

<div style="display:grid;grid-template-columns:280px 280px 280px 280px;column-gap:36px;margin-top:32px">
<div>
<div class="h">MOVE 1 · STARTING</div>
{ROLL}
<p class="note"><b>The ring is how far round it has turned</b>, filling orange. Full, one beep, and the next move shows.</p>
</div>
<div>
<div class="h">MOVE 2 · HALF WAY</div>
{TIP}
<p class="note">The bar at the top: orange for a move done, white for this one. Half way round in moves 2 and 3 the screen faces away; keep turning the same way and it faces you again.</p>
</div>
<div>
<div class="h">MOVE 3 · NEARLY ROUND</div>
{TURN}
<p class="note">After move 3: board 2.4, a pass or what stopped it.</p>
</div>
<div>
<div class="h">HOW IT COUNTS</div>
<p class="note" style="margin-top:0"><b>Either way round.</b> Clockwise or anticlockwise, whichever is easier.</p>
<p class="note"><b>Change your grip as you need.</b> Stop half way to take it in the other hand: the ring keeps its count. Turning back takes it off again.</p>
<p class="note"><b>Only the turn about the move's own axis counts</b>; a hand that wobbles does not matter.</p>
</div>
</div>

<div style="margin-top:44px">
<div class="h">THE MOVES</div>
<div style="display:flex;gap:20px;width:1264px">
{manual(1, "roll", "Steering wheel", "Hold it upright, screen towards you. Turn it like a steering wheel, all the way round until it is upright again. About 3 seconds.")}
{manual(2, "tip", "Somersault", "Tip the top away from you, over and on round underneath, until the screen faces you again. About 3 seconds.")}
{manual(3, "turn", "Revolving door", "Turn it like a revolving door, all the way round until the screen faces you again. About 3 seconds.")}
</div>
</div>

<div style="margin-top:44px;display:flex;gap:36px">
<div style="width:614px">
<div class="h">THE BEEPS: ONLY BETWEEN MOVES</div>
<p class="note" style="margin-top:0">A beep sounds only when a move is done, as the unit comes back round to face you: the beeper disturbs the compass while it sounds. One short beep per move, and one after the still step.</p>
</div>
<div style="width:614px">
<div class="h">WHAT SHOWS, WHAT DOES NOT</div>
<p class="note" style="margin-top:0">The moves show no numbers: the compass is still learning while it turns. The end (board 2.4) shows the field and the accuracy reached.</p>
</div>
</div>
"""
