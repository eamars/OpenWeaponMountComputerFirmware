from parts import *

TITLE = "Before you start, and holding it still"
FILE = "11_compass_start_and_still"

INTRO_NEW = portrait("Compass", "Not calibrated", "",
                     "<b>Off the rifle, outdoors,</b> away from steel. Phone and keys in another pocket.",
                     [("Start", "go"), ("Cancel", "no")], caption_colour="#ffb74d")
INTRO_DONE = portrait("Compass", "Calibrated, 52 uT", "",
                      "<b>Off the rifle, outdoors,</b> away from steel. Phone and keys in another pocket.",
                      [("Start", "go"), ("Cancel", "no")])
STILL = portrait("Set it down", "Still", ring(0.6, "#ff9800", "still"),
                 "On a table or the ground. Hands off until it beeps.", [("Cancel", "no")])
MOVED = portrait("Set it down", "Still", ring(0.0, "#ff9800", "still"),
                 "<b>It moved.</b> Hands off until it beeps.", [("Cancel", "no")])


def keep_away(icon, what, distance):
    return (f'<div style="flex:1;background:#202023;border-radius:14px;padding:18px 20px;display:flex;gap:18px;'
            f'align-items:center">{icon}<div><div style="font-size:15px;color:#f0f0f0;font-weight:600">{what}</div>'
            f'<div style="font-size:28px;font-weight:600;color:#ffb74d;margin-top:2px">{distance}</div></div></div>')


ICON = ('<svg width="56" height="56" viewBox="0 0 24 24" fill="none" stroke="#d0d0d4" stroke-width="1.6" '
        'stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">{}</svg>')
CAR = ICON.format('<path d="M3 15 L4.5 9.5 Q5 8 6.5 8 L17.5 8 Q19 8 19.5 9.5 L21 15 L21 18 L3 18 z"></path>'
                  '<circle cx="7" cy="18" r="2"></circle><circle cx="17" cy="18" r="2"></circle>'
                  '<line x1="3" y1="13" x2="21" y2="13"></line>')
RIFLE = ICON.format('<path d="M2 11 L15 11 L22 9.5 L22 11.5 L15 13 L12 13 L10 17 L7.5 17 L8.5 13 L2 13 z"></path>'
                    '<rect x="9" y="8" width="6" height="2" rx="1"></rect>')
PHONE = ICON.format('<rect x="7" y="2.5" width="10" height="19" rx="2"></rect><line x1="11" y1="18.5" x2="13" y2="18.5">'
                    '</line>')

INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">The routine runs in portrait (rotation 0) whatever the unit's rotation, as the factory routine does: the unit is in the hand, off the rifle, and the moves on board 12 are told from the unit held upright. Settings comes back in the unit's own rotation afterwards.</p>

<div style="display:grid;grid-template-columns:280px 280px 280px 280px;column-gap:36px;margin-top:32px">
<div>
<div class="h">1 · THE FIRST SCREEN</div>
{INTRO_NEW}
<p class="note"><b>Where, in one sentence</b>, before anything starts: the place is what decides a pass. The line under the title says the state.</p>
</div>
<div>
<div class="h">1 · CALIBRATED BEFORE</div>
{INTRO_DONE}
<p class="note">The same screen once calibrated. Cancel (or Back) leaves everything as it was.</p>
</div>
<div>
<div class="h">2 · SET IT DOWN, STILL</div>
{STILL}
<p class="note"><b>3 seconds, hands off.</b> The ring fills orange while the unit is still, as the factory routine's capture does. One beep, then board 12.</p>
</div>
<div>
<div class="h">2 · IT MOVED</div>
{MOVED}
<p class="note">A touch or a knock empties the ring and the count starts again. No failure: it waits.</p>
</div>
</div>

<div style="margin-top:44px">
<div class="h">WHERE TO DO IT (FOR THE MANUAL)</div>
<div style="display:flex;gap:20px;width:1264px">
{keep_away(CAR, "Vehicles, steel buildings, barricades", "10 m")}
{keep_away(RIFLE, "The rifle, a radio, a handgun", "half a metre")}
{keep_away(PHONE, "Phone, keys, spare batteries", "another pocket")}
</div>
<p class="note">The distances are the TruPulse 360i's (6 in, 18 in, 30 ft), rounded. Ours are set from step 1's measurements; until then they are a borrowed rule, not a measured one. Outdoors, because a building's steel bends the field.</p>
</div>

<div style="margin-top:44px;display:flex;gap:36px">
<div style="width:614px">
<div class="h">WHY THE STILL STEP</div>
<p class="note" style="margin-top:0">The gyroscope learns its zero only when the unit is truly still (its maker: 2 to 3 seconds). On a rifle it never is: slow turns on the turret fooled it into a heading that ran away by 17 to 20 degrees (ADR-023 step 2). Three seconds on a table gives it a good zero for the day, saved with the rest at the end.</p>
</div>
<div style="width:614px">
<div class="h">WHAT IT DOES NOT ASK</div>
<p class="note" style="margin-top:0">No facing north, no fixed positions to hold, no button presses between moves: the BNO085 fits while it is turned, so the routine follows it (the TruPulse's twelve held positions suit its own fitting, not this sensor's). No accelerometer faces: the level's zero is the factory's and stays (ADR-025, unless step 1 shows a faces step leaves it within 0.02°).</p>
</div>
</div>
"""
