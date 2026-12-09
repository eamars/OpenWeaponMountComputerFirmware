from parts import *

TITLE = "The end: pass, or why not"
FILE = "2.4_compass_end"

PASS = portrait("Pass", "Saved",
                '<div style="display:flex;flex-direction:column;align-items:center;gap:4px;margin:6px 0 10px">'
                '<span class="cap">Accuracy</span><span style="font-size:40px;line-height:46px;font-weight:500">High</span>'
                '</div>' + gauge(52, "Field") +
                '<span class="cap" style="width:248px;text-align:left">steady to 2.2 uT</span>',
                "", [("Done", "go")], title_colour="#8bc34a")
STRONG = portrait("Strong field", "Not saved yet", gauge(130, "Field"),
                  "<b>Move away</b> from metal.",
                  [("Try again", "go"), [("Cancel", "no"), ("Save", "red")]], title_colour="#ffb300")
SETTLE = portrait("Did not settle", "Old calibration kept", "",
                  "<b>Turn it all the way round</b> each time, a little slower.",
                  [("Try again", "go"), ("Cancel", "no")], title_colour="#ff5722")
UNSTEADY = portrait("Not steady", "Old calibration kept", "",
                    "<b>The field changed</b> as it turned. Move away from metal.",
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
{box("Settings › Calibrate › Compass", "or when the unit asks")}{ARROW}
{box("Where", "Start")}{ARROW}
{box("Set it down", "3 s still · beep")}{ARROW}
{box("Steering wheel", "round · beep")}{ARROW}
{box("Somersault", "round · beep")}{ARROW}
{box("Revolving door", "round · beep")}{ARROW}
<div style="display:flex;flex-direction:column;gap:8px">
{box("Pass", "saved · Done", "#1f2a14", "#8bc34a", "#c5e1a5", 170)}
{box("Strong field", "Save anyway, or try again", "#2e2610", "#ffb300", "#ffe082", 170)}
{box("Did not settle", "old kept · try again", "#2e1a14", "#ff5722", "#ffab91", 170)}
{box("Not steady", "old kept · try again", "#2e1a14", "#ff5722", "#ffab91", 170)}
</div>
</div>
"""

INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">After the three moves it ends at once, in one of four screens: a pass, saved; a strong field, which you may save anyway; or a failure that says why and keeps the calibration the unit had. Cancel at any step also keeps it.</p>

<div style="display:grid;grid-template-columns:280px 280px 280px 280px;column-gap:36px;margin-top:32px">
<div>
<div class="h">PASS</div>
{PASS}
<p class="note"><b>Saved when it passes</b>: there is no Save button. It shows the accuracy reached and the field, which the unit keeps to compare against (board 2.1).</p>
</div>
<div>
<div class="h">STRONG FIELD</div>
{STRONG}
<p class="note"><b>The field read far stronger than the Earth's as it turned:</b> something magnetic is close, and bearings may be off. Best: move away and Try again. <b>Save</b> keeps this calibration anyway, where no better spot can be had. Judged first, however sure the compass is.</p>
</div>
<div>
<div class="h">DID NOT SETTLE</div>
{SETTLE}
<p class="note">After the three moves, in a field of normal strength, the compass is still unsure of itself (its accuracy under medium): most often a turn that did not go all the way round. Try again starts at the still step.</p>
</div>
<div>
<div class="h">NOT STEADY</div>
{UNSTEADY}
<p class="note">The compass is sure of itself, but the field's strength changed as it turned: it passed near something magnetic.</p>
</div>
</div>

<div style="margin-top:44px;display:flex;gap:36px;align-items:flex-start">
<div style="width:614px">
<div class="h">PASS, IN NUMBERS</div>
<table style="width:614px">
<tbody>
<tr><td style="color:#fff;width:150px">Accuracy</td><td>medium or high, the compass's own judgement</td></tr>
<tr><td style="color:#fff">Field</td><td>steady as it turns: its typical change under 5 uT</td></tr>
<tr><td style="color:#fff">Strength</td><td>Clear or Some on the gauge, up to 80 uT; above, Strong field asks</td></tr>
</tbody>
</table>
</div>
<div style="width:614px">
<div class="h">ONE TRY, THEN WHY</div>
<p class="note" style="margin-top:0">The moves run once. If they do not pass, the screen says what stopped it straight away, and Try again is yours to choose.</p>
</div>
</div>

<div style="margin-top:44px">
<div class="h">THE WHOLE ROUTINE</div>
{FLOW}
<p class="note">About a minute: a few seconds to read the first screen, 3 seconds still, three full turns of about 3 seconds each with a beep after each. Cancel at any step goes back where it came from with the old calibration.</p>
</div>
"""
