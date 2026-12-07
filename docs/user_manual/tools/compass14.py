from parts import *

TITLE = "Under the screens (for the owner, not the manual)"
FILE = "14_compass_under_the_screens"

INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">What the sensor is told and what is kept, screen by screen; and what step 1 must settle before the screens are built. The moves and the pass come from the BNO085's datasheet (1000-3927, section 3) and the SH-2 manual (1000-3625, 6.4).</p>

<div style="margin-top:32px">
<div class="h">SCREEN BY SCREEN</div>
<table style="width:1264px">
<thead><tr><th style="width:170px">Screen</th><th style="width:330px">The sensor</th><th style="width:330px">What the unit reads</th><th>Kept</th></tr></thead>
<tbody>
<tr><td style="color:#fff">In use (no routine)</td><td>Gyroscope calibration on, magnetometer and accelerometer off (as today); periodic saving off</td><td>The rotation vector's bearing; the calibrated field's strength against the record (board 10's states)</td><td>Nothing</td></tr>
<tr><td style="color:#fff">First screen</td><td>As in use</td><td>The record, for the line under the title</td><td>Nothing</td></tr>
<tr><td style="color:#fff">Set it down</td><td>Gyroscope and magnetometer calibration on; the rotation vector and the calibrated field reported every 20 ms</td><td>Stillness, from the game rotation vector, as the factory routine's capture</td><td>Nothing yet</td></tr>
<tr><td style="color:#fff">The three moves</td><td>As set down</td><td>The angle turned about each axis (gyroscope); the field's strength and the status, skipped while the beeper sounds</td><td>Nothing yet</td></tr>
<tr><td style="color:#fff">Pass</td><td>Save DCD (the sensor's calibration data, to its own flash); then the magnetometer's calibration off</td><td></td><td>The sensor's flash; our record in NVS, a namespace of its own: the date and the field's strength. No stored layout changes</td></tr>
<tr><td style="color:#fff">Fail or Cancel</td><td>The magnetometer's calibration off; the old calibration put back (see below)</td><td></td><td>Nothing: the old calibration and record stay</td></tr>
</tbody>
</table>
</div>

<div style="margin-top:44px;display:flex;gap:36px;align-items:flex-start">
<div style="width:614px">
<div class="h">THE HARD PART: KEEPING THE OLD ONE</div>
<p class="note" style="margin-top:0">During the routine the sensor learns in its RAM, over the calibration it loaded from its flash. Putting the old one back means reloading the flash without saving the RAM first, and the datasheet (3.4) says the sensor <b>writes its RAM to flash at any reset that is not a power-up</b>. The firmware resets it by its reset pin at every boot. If a pin reset counts, a failed routine followed by a restart would keep the failed calibration.</p>
<p class="note">So step 1 reads, on a unit: after a routine left unsaved, the field and status just after a restart, against just after a power-off. The answer decides how Fail keeps the old one: a restart is enough; or the sensor must be powered off and on (a power-up does not save), if the board can do that; or, if neither, a failure says the compass must be calibrated again, and the bearing shows "Calibrate the compass" until it passes.</p>
</div>
<div style="width:614px">
<div class="h">OPEN, SETTLED BY STEP 1</div>
<table style="width:614px">
<tbody>
<tr><td style="color:#fff;width:200px">Keeping the old one</td><td>whether a pin reset saves the sensor's RAM (above)</td></tr>
<tr><td style="color:#fff">Survives a power-off</td><td>the calibration back after the PMIC switches the unit off and on, with Save DCD</td></tr>
<tr><td style="color:#fff">Pass thresholds</td><td>the field's spread allowed, and how many rounds a good place needs</td></tr>
<tr><td style="color:#fff">Asking to be redone</td><td>how far is far, how long a moment is (board 10)</td></tr>
<tr><td style="color:#fff">Distances</td><td>ours in place of the TruPulse's (board 11)</td></tr>
<tr><td style="color:#fff">Periodic saving</td><td>its default, read before it is switched off</td></tr>
<tr><td style="color:#fff">The rifle</td><td>the bearing on the rifle after a bare-unit pass, against map bearings; over 20 degrees goes back to the owner</td></tr>
</tbody>
</table>
</div>
</div>

<div style="margin-top:44px">
<div class="h">NOT ON THESE BOARDS, ON PURPOSE</div>
<p class="note" style="margin-top:0">A calibration on the rifle; a correction of the beeper's field in the firmware (avoided instead: no reading while it sounds); the accelerometer's faces (the factory's, unless step 1 says otherwise); Clear DCD, anywhere; the direction of fire itself (ADR-023 step 7b, its own ADR).</p>
</div>
"""
