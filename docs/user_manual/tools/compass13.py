from parts import *

TITLE = "The end: pass, or why not"
FILE = "13_compass_pass_or_fail"

PASS = portrait("Pass", "Saved",
                '<div style="display:flex;flex-direction:column;align-items:center;gap:4px;margin-top:6px">'
                '<span class="cap">Accuracy</span><span style="font-size:40px;line-height:46px;font-weight:500">High</span>'
                '<span class="cap" style="margin-top:10px">Field</span>'
                '<span style="font-size:40px;line-height:46px;font-weight:500">52 uT</span>'
                '<span class="cap">steady within 3.2 uT</span></div>',
                "", [("Done", "go")], title_colour="#8bc34a")
STRONG = portrait("Field too strong", None, "",
                  "<b>Something magnetic is close.</b> Move away from steel and your phone."
                  "<br><br>The old calibration is kept.",
                  [("Try again", "go"), ("Cancel", "no")], title_colour="#ff5722")
SETTLE = portrait("Did not settle", None, "",
                  "<b>Turn it more slowly,</b> all the way over each time."
                  "<br><br>The old calibration is kept.",
                  [("Try again", "go"), ("Cancel", "no")], title_colour="#ff5722")


def box(text, sub="", colour="#2c2c30", border="#3a3a3e", fg="#f0f0f0", w=118):
    s = f'<div style="font-size:12px;color:#a8a8ad;margin-top:3px">{sub}</div>' if sub else ""
    return (f'<div style="width:{w}px;box-sizing:border-box;background:{colour};border:1px solid {border};'
            f'border-radius:10px;padding:10px 12px;text-align:center"><div style="font-size:14px;font-weight:600;'
            f'color:{fg}">{text}</div>{s}</div>')


ARROW = ('<svg width="24" height="14" viewBox="0 0 24 14" aria-hidden="true"><line x1="1" y1="7" x2="17" y2="7" '
         'stroke="#8e8e93" stroke-width="2"></line><polyline points="13,2 21,7 13,12" fill="none" stroke="#8e8e93" '
         'stroke-width="2"></polyline></svg>')

FLOW = f"""
<div style="display:flex;align-items:center;gap:6px">
{box("Settings › Compass", "or the bearing's cell")}{ARROW}
{box("Where", "Start")}{ARROW}
{box("Set it down", "3 s still · beep")}{ARROW}
{box("Upside down", "beep")}{ARROW}
{box("Tip it over", "beep")}{ARROW}
{box("Turn it away", "beep")}{ARROW}
<div style="display:flex;flex-direction:column;gap:8px">
{box("Pass", "saved · Done", "#1f2a14", "#8bc34a", "#c5e1a5", 170)}
{box("Not settled yet", "back to Upside down, 3 rounds at most", "#2c2c30", "#ffb74d", "#ffe0b2", 170)}
{box("Did not settle", "after 3 rounds · old kept", "#2e1a14", "#ff5722", "#ffab91", 170)}
{box("Field too strong", "at any move · old kept", "#2e1a14", "#ff5722", "#ffab91", 170)}
</div>
</div>
"""

INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">It ends in one of three screens, in the TruPulse's terms: a pass, saved at once; or a failure that says why and keeps the calibration the unit had. Cancel, at any step, also keeps it.</p>

<div style="display:grid;grid-template-columns:280px 280px 280px 316px;column-gap:36px;margin-top:32px">
<div>
<div class="h">PASS</div>
{PASS}
<p class="note"><b>Saved when it passes, no Save button</b>: a pass is what was asked for (rule 5). The accuracy reached and the field it settled on, the field also kept as the record (the field, in uT) that board 10 compares against.</p>
</div>
<div>
<div class="h">FIELD TOO STRONG</div>
{STRONG}
<p class="note">The field read far stronger than the Earth's (25 to 65 µT anywhere on it): something magnetic is near. Said as soon as it is seen, at any move.</p>
</div>
<div>
<div class="h">DID NOT SETTLE</div>
{SETTLE}
<p class="note">Three rounds of moves and the compass's accuracy is still under medium, or its field still changes as it turns. Try again starts again at the still step.</p>
</div>
<div>
<div class="h">PASS, IN NUMBERS</div>
<table style="width:316px">
<tbody>
<tr><td style="color:#fff;width:120px">Accuracy</td><td>medium or high: the sensor's own status, 2 or 3</td></tr>
<tr><td style="color:#fff">Field</td><td>steady as it turns: its spread within a few µT</td></tr>
<tr><td style="color:#fff">Strength</td><td>near the Earth's: 25 to 65 µT</td></tr>
</tbody>
</table>
<div class="open"><b>Open, from step 1:</b> the spread allowed, and whether a strength well inside 25 to 65 µT is a fair test or the place's own value (a model of the Earth's field for the site) is needed.</div>
<p class="note">Low and high are the sensor's words turned into the user's: status 1 low, 2 medium, 3 high. Status 0 (unreliable) reads as low too.</p>
</div>
</div>

<div style="margin-top:44px">
<div class="h">THE WHOLE ROUTINE</div>
{FLOW}
<p class="note">About a minute: a few seconds to read the first screen, 3 seconds still, three moves of about 2 seconds each with the beeps between, and the fit settling. Cancel at any step goes back where it came from with the old calibration.</p>
</div>
"""
