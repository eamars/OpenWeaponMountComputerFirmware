from parts import *
from screens import page_p

TITLE = "Compass calibration: where it lives, and when it asks"
FILE = "10_compass_where_and_when"

COMPASS_ICON = ('<svg width="30" height="30" viewBox="0 0 24 24" fill="none" stroke="#ff9800" stroke-width="2.2" '
                'stroke-linejoin="round" aria-hidden="true"><circle cx="12" cy="12" r="10"></circle>'
                '<polygon points="12,4 14.5,12 12,20 9.5,12" fill="#ff9800" stroke="none"></polygon></svg>')
DISPLAY_ICON = ('<svg width="30" height="30" viewBox="0 0 24 24" fill="none" stroke="#ff9800" stroke-width="2.2" '
                'stroke-linejoin="round" aria-hidden="true"><rect x="3" y="4" width="18" height="16" rx="2"></rect>'
                '<polyline points="6,17 10,11 13,14 15,12 18,17"></polyline></svg>')
BACK = ('<button aria-label="Back to Settings" style="width:122px;height:96px;border:0;border-radius:22px;'
        'background:#424242;display:flex;align-items:center;justify-content:center"><svg width="40" height="40" '
        'viewBox="0 0 24 24" fill="none" stroke="#ff9800" stroke-width="3" stroke-linecap="round" '
        'stroke-linejoin="round" aria-hidden="true"><polyline points="15,5 8,12 15,19"></polyline></svg></button>')


def hub_row(icon, label, value, value_colour="#ff9800", width=440, height=122):
    return (f'<button class="row" style="height:{height}px;width:{width}px;flex-direction:row;align-items:center;'
            f'gap:16px;justify-content:flex-start">{icon}<span style="display:flex;flex-direction:column"><span class="lab">{label}</span>'
            f'<span class="val" style="color:{value_colour}">{value}</span></span></button>')


def fire_cell(top, value, sub=None, colour="#fff", dot=False):
    d = ('<span style="position:absolute;top:12px;right:14px;width:12px;height:12px;border-radius:6px;'
         'background:#ff9800"></span>') if dot else ""
    s = f'<span class="cap" style="font-size:18px;line-height:22px">{sub}</span>' if sub else ""
    return (f'<button class="cell" style="width:133px;height:122px;position:relative">{d}'
            f'<span class="cap">{top}</span><span style="font-size:{36 if len(value) < 6 else 22}px;'
            f'line-height:{42 if len(value) < 6 else 27}px;font-weight:500;color:{colour}">{value}</span>{s}</button>')


INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">The user calibrates the compass on the bare unit, in about a minute: from Settings, or from where a bearing is shown when the unit asks. Settings says whether it is calibrated, and a bearing is shown only when it can be trusted.</p>

<div style="display:flex;gap:36px;margin-top:32px;align-items:flex-start">
<div style="width:280px">
<div class="h">SETTINGS › CALIBRATE</div>
{page_p("Calibrate", [dict(info="Level zero +0.4°<br>Hold the angle box on the level to set it"), ("Compass", "Calibrated, 52 uT"), ("Factory calibration", "Once, at the factory")])}
<p class="note"><b>Compass, in Settings › Calibrate.</b> Its line says the state: <b>Not calibrated</b>, or <b>Calibrated, 52 uT</b> (the field at the last pass).</p>
</div>
<div style="width:280px">
<div class="h">THE COMPASS PAGE</div>
{page_p("Compass", [("Calibrate", "About a minute"), dict(info="Not calibrated<br>Field now 187 uT<br>Accuracy now: Low")])}
<p class="note"><b>One action, then what the unit knows.</b> Calibrate opens the routine (boards 11 to 13). The state: the last pass's field, the field now, and the compass's accuracy now (Low, Medium, High).</p>
</div>
<div style="width:280px">
<div class="h">CALIBRATED</div>
{page_p("Compass", [("Calibrate", "About a minute"), dict(info="Calibrated, 52 uT<br>Field now 53 uT<br>Accuracy now: High")])}
<p class="note">No date: the unit has no clock. No Reset row: clearing the sensor's calibration would wipe the factory's accelerometer calibration too.</p>
</div>
<div style="width:280px">
<div class="h">THE FIELD OFF THE RECORD</div>
{page_p("Compass", [("Calibrate", "Field off the recorded"), dict(info="Calibrated, 52 uT<br>Field now 71 uT<br>Accuracy now: Medium")])}
<p class="note">When the field now is 15 uT or more from the recorded one, the Calibrate row says so. The page reads the field only while it is open.</p>
</div>
</div>

<div style="margin-top:44px">
<div style="grid-column:span 2">
<div class="h">WHERE A BEARING IS SHOWN</div>
<div style="display:flex;gap:36px;align-items:flex-start">
<div class="scr L" style="display:flex;flex-direction:column;gap:20px">
<div style="display:flex;gap:20px;height:122px">
<div style="flex:1;display:flex;flex-direction:column;align-items:center;justify-content:center"><div class="cap">Elevation</div><div style="font-size:80px;line-height:86px;font-weight:500;letter-spacing:-1px">3.5</div></div>
<div style="flex:1;display:flex;flex-direction:column;align-items:center;justify-content:center"><div class="cap">Wind</div><div style="font-size:80px;line-height:86px;font-weight:500;letter-spacing:-1px">R0.9</div></div>
</div>
<div style="display:flex;gap:20px;height:122px">
{fire_cell("Range", "520")}
{fire_cell("Wind", "4.0")}
{fire_cell("Firing", "245°")}
</div>
</div>
<div style="display:flex;flex-direction:column;gap:20px">
<div style="display:flex;gap:20px">
{fire_cell("Firing", "Calibrate", "the compass")}
{fire_cell("Firing", "245°", None, "#fff", True)}
{fire_cell("Firing", "—", "field disturbed")}
</div>
<p class="note" style="margin:0;max-width:440px"><b>Not calibrated:</b> no bearing at all, and the cell says what to do; a tap opens the routine. <b>Asks to be redone:</b> the bearing still shows, with an orange dot; the Compass page says why. <b>Field disturbed:</b> while the field is far from the recorded one (a vehicle, a steel barricade), no bearing; it comes back by itself. A wrong bearing is worse than none.</p>
</div>
</div>
<p class="note">The resolver's screen with a third cell, <b>Firing</b>: the direction of fire, from the compass.</p>
</div>

</div>

<div style="margin-top:44px">
<div class="h">WHEN IT ASKS, AND WHAT IT SAYS</div>
<table style="width:1264px">
<thead><tr><th style="width:250px">What the unit sees</th><th style="width:240px">Settings line</th><th style="width:220px">Where a bearing is</th><th>Why</th></tr></thead>
<tbody>
<tr><td style="color:#fff">No pass recorded</td><td>Not calibrated</td><td>Calibrate the compass</td><td>Uncalibrated, the sensor's heading is "highly suspect" (its maker).</td></tr>
<tr><td style="color:#fff">A pass recorded, the field as recorded</td><td>Calibrated, 52 uT</td><td>the bearing</td><td>The normal state.</td></tr>
<tr><td style="color:#fff">The field far from the recorded one, for a moment</td><td>(no change)</td><td>— field disturbed</td><td>Something magnetic is near: it goes when the unit moves away. Not the calibration's fault.</td></tr>
<tr><td style="color:#fff">The field far from the recorded one wherever the unit goes</td><td>Field off the recorded</td><td>the bearing, orange dot</td><td>The unit itself changed: a magnet near it, a knock, a repair. The TruPulse asks the same after a magnet, a battery door opened or a temperature change.</td></tr>
</tbody>
</table>
</div>
"""
