from parts import *
from screens import page_p

TITLE = "The compass: where it lives, and when it asks"
FILE = "2.1_compass"



INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">Calibrate the compass on the bare unit, off the rifle, in about a minute: in Settings › Calibrate › Compass, or when the unit asks. A bearing is shown only when it can be trusted.</p>

<div style="display:flex;gap:36px;margin-top:32px;align-items:flex-start">
<div style="width:280px">
<div class="h">SETTINGS › CALIBRATE</div>
{page_p("Calibrate", [dict(info="Level zero +0.4°<br>Hold the angle box on the level to set it"), ("Compass", "Calibrated, 52 uT")])}
<p class="note"><b>Compass, in Settings › Calibrate.</b> Its line says the state: <b>Not calibrated</b>, or <b>Calibrated, 52 uT</b> (the field at the last pass).</p>
</div>
<div style="width:280px">
<div class="h">THE COMPASS PAGE</div>
{page_p("Compass", [("Calibrate", "About a minute"), dict(info="Not calibrated<br>Field now 187 uT<br>Accuracy now: Low")])}
<p class="note"><b>Calibrate</b> starts the routine (boards 2.2 to 2.4). Under it: the field at the last pass, the field now, and the accuracy now (Low, Medium, High).</p>
</div>
<div style="width:280px">
<div class="h">CALIBRATED</div>
{page_p("Compass", [("Calibrate", "About a minute"), dict(info="Calibrated, 52 uT<br>Field now 53 uT<br>Accuracy now: High")])}
<p class="note">Calibrated: the field at the last pass, and now close to it.</p>
</div>
<div style="width:280px">
<div class="h">THE FIELD OFF THE RECORD</div>
{page_p("Compass", [("Calibrate", "Field off the recorded"), dict(info="Calibrated, 52 uT<br>Field now 71 uT<br>Accuracy now: Medium")])}
<p class="note">When the field now is 15 uT or more from the one at the last pass, the Calibrate row says so: calibrate again.</p>
</div>
</div>

<div style="margin-top:44px">
<div class="h">WHEN IT ASKS, AND WHAT IT SAYS</div>
<table style="width:1264px">
<thead><tr><th style="width:300px">What you see</th><th style="width:420px">What it means</th><th>What to do</th></tr></thead>
<tbody>
<tr><td style="color:#fff">Not calibrated</td><td>The compass has never passed: no bearing is shown</td><td>Calibrate it</td></tr>
<tr><td style="color:#fff">Calibrated, 52 uT</td><td>All is well</td><td>Nothing</td></tr>
<tr><td style="color:#fff">Field off the recorded</td><td>The unit itself has changed: a magnet near it, a knock, a repair</td><td>Calibrate again</td></tr>
<tr><td style="color:#fff">A bearing gone for a moment</td><td>Something magnetic is near: a vehicle, a steel barricade</td><td>Move away; it comes back by itself</td></tr>
</tbody>
</table>
</div>
"""
