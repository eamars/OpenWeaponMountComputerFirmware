from parts import *

TITLE = "Before you start, and holding it still"
FILE = "2.2_compass_start"

INTRO_NEW = portrait("Compass", "Not calibrated", "",
                     "<b>Off the rifle, outdoors,</b> away from steel. Phone and keys in another pocket.",
                     [("Start", "go"), ("Cancel", "no")], caption_colour="#ffb74d")
INTRO_DONE = portrait("Compass", "Calibrated, 52 uT", gauge(52),
                      "<b>Outdoors,</b> off the rifle.",
                      [("Start", "go"), ("Cancel", "no")])
CHARGER = portrait("Compass", "On the charger", "",
                   "<b>Unplug the charger.</b> Its current bends the field.",
                   [("Start", "go"), ("Cancel", "no")], caption_colour="#ffb74d")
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
PLUG = ICON.format('<path d="M8 3 L8 8 M16 3 L16 8"></path><path d="M5 8 L19 8 L19 11 Q19 16 12 16 Q5 16 5 11 z">'
                   '</path><path d="M12 16 L12 21"></path>')
PHONE = ICON.format('<rect x="7" y="2.5" width="10" height="19" rx="2"></rect><line x1="11" y1="18.5" x2="13" y2="18.5">'
                    '</line>')

INNER = f"""
<h1 style="margin:0;font-size:28px;font-weight:600">{TITLE}</h1>
<p style="margin:8px 0 0;font-size:15px;color:#a8a8ad;max-width:1180px">The routine runs in portrait whatever the unit's rotation: the unit is in your hand, off the rifle, and the moves on board 2.3 are told from the unit held upright. Settings comes back in the unit's own rotation afterwards.</p>

<div style="display:grid;grid-template-columns:280px 280px 280px 280px;column-gap:36px;margin-top:32px">
<div>
<div class="h">1 · THE FIRST SCREEN</div>
{INTRO_NEW}
<p class="note"><b>Where to do it</b>, before anything starts: the place decides whether it passes. The line under the title says whether it is calibrated.</p>
</div>
<div>
<div class="h">1 · CALIBRATED BEFORE</div>
{INTRO_DONE}
<p class="note">Once calibrated, <b>the gauge shows the field where you stand</b>, live: walk until it reads Clear, then Start. Cancel (or Back) leaves everything as it was.</p>
</div>
<div>
<div class="h">2 · SET IT DOWN, STILL</div>
{STILL}
<p class="note"><b>3 seconds on a table, hands off.</b> The ring fills orange only while the unit lies on a table or the ground; in a hand it stays empty and waits. One beep, then board 2.3.</p>
</div>
<div>
<div class="h">2 · IT MOVED</div>
{MOVED}
<p class="note">Picking it up, a touch or a knock empties the ring and the count starts again. No failure: it waits.</p>
</div>
</div>

<div style="display:flex;gap:36px;margin-top:36px;align-items:flex-start">
<div style="width:280px">
<div class="h">1 · ON THE CHARGER</div>
{CHARGER}
</div>
<div style="width:280px;padding-top:23px">
<p class="note" style="margin-top:0"><b>On USB power, the first screen asks you to unplug it</b> in place of where to stand: the charging current bends the field near the compass several times over the Earth's. Start still works; unplugged, the screen goes back to where to do it.</p>
</div>
</div>

<div style="margin-top:44px">
<div class="h">WHERE TO DO IT</div>
<div style="display:flex;gap:20px;width:1264px">
{keep_away(CAR, "Vehicles, steel buildings, barricades", "10 m")}
{keep_away(RIFLE, "The rifle, a radio, a handgun", "half a metre")}
{keep_away(PHONE, "Phone, keys, spare batteries", "another pocket")}
{keep_away(PLUG, "The charger, a power bank", "unplugged")}
</div>
<p class="note">Outdoors, because a building's steel bends the field. Unplugged, because the current charging it does too: on USB power the first screen says so.</p>
</div>

<div style="margin-top:44px">
<div class="h">THE GAUGE: HOW CLEAR THE SPOT IS</div>
<div style="display:flex;gap:20px;width:1264px">
{"".join(f'<div style="flex:1;background:#202023;border-radius:14px;padding:18px 20px;display:flex;flex-direction:column;gap:12px;font-family:Montserrat,sans-serif">{gauge(ut, width=368)}<div style="font-family:Inter,sans-serif;font-size:14px;line-height:20px;color:#c8c8cc">{text}</div></div>'
         for ut, text in [(52, "<b style='color:#f0f0f0'>Clear:</b> the Earth's field alone, 20 to 65 uT. A good spot."),
                          (72, "<b style='color:#f0f0f0'>Some:</b> something magnetic within a few metres. Move a little."),
                          (130, "<b style='color:#f0f0f0'>Strong:</b> steel or a magnet close by. Move away from it.")])}
</div>
<p class="note">The bar is the field's strength; the green part is the Earth's own anywhere on it. Before its first calibration the reading still carries the unit's own magnetism, so the gauge shows only once it has been calibrated, and on the screens at the end (board 2.4).</p>
</div>

<div style="margin-top:44px;display:flex;gap:36px">
<div style="width:614px">
<div class="h">WHY IT STARTS STILL</div>
<p class="note" style="margin-top:0">Three seconds still on a table let the compass find its zero, so the bearing does not drift. On a rifle the unit is never still enough.</p>
</div>
<div style="width:614px">
<div class="h">WHAT IT DOES NOT ASK</div>
<p class="note" style="margin-top:0">No facing north, no positions to hold, no buttons between moves. The level and its zero are not touched.</p>
</div>
</div>
"""
