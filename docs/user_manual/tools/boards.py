"""The user manual's boards: the screens drawn as a design guide, from firmware v1.4.1 in its default settings."""
import screens
from layout import col, head, note, row, snap, table, title


def tile(text, kind="other"):
    style = {"centre": "background:#2c2c30;border:2px solid #ff9800;color:#fff;font-weight:600",
             "other": "background:#2c2c30;color:#d0d0d4",
             "none": "border:1px dashed #4a4a4e;color:#6d6d72"}[kind]
    return (f'<div style="border-radius:8px;font-size:13px;display:flex;flex-direction:column;align-items:center;justify-content:center;'
            f'text-align:center;{style}">{text}</div>')


MAP = ('<div style="display:grid;grid-template-columns:repeat(3,96px);grid-template-rows:repeat(3,64px);gap:10px">'
       + tile("", "none") + tile("Timer<br><span style=\'color:#8e8e93\'>swipe down</span>") + tile("", "none")
       + tile("", "none") + tile("Level", "centre")
       + tile("Settings<br><span style=\'color:#8e8e93\'>swipe left</span>")
       + tile("", "none") + tile("Dope card<br><span style=\'color:#8e8e93\'>swipe up</span>") + tile("", "none")
       + '</div>')

B1 = dict(file="0.1_at_a_glance", title="The unit at a glance", inner=title(
    "The unit at a glance",
    "Four screens around the level, the power key, and how the unit saves its battery.") +
    row(col(316, head("WHERE THE SCREENS ARE"), MAP,
            note("<b>The level is home.</b> Swipe from it to the others; swipe back the opposite way. The finger "
                 "moves the way the hint says: down for the timer above, up for the dope card below, left for "
                 "Settings."),
            note("The timer and the dope card can be reached only while the level shows what needs them (board 3.2): "
                 "the timer with <b>Match</b>, the dope card with <b>Match</b> or <b>Dope</b>. Settings is always "
                 "there.")),
        snap("r2_tile_level", "Level"), snap("r2_tile_timer", "Timer"), snap("r2_tile_settings", "Settings")) +
    row(col(400, head("THE POWER KEY"),
            table(["Press", "Does"], [
                ["Short press", "Turns the unit on; wakes it"],
                ["Hold about 1 s", "The Power menu: Reboot, Power off, Cancel"],
                ["Hold 10 s", "The hardware restarts the unit (if it ever stops answering)"],
            ], width=400, widths=[130, None]),
            note("The menu asks nothing more: Power off turns it off at once.")),
        snap("r2_power_menu", "The Power menu"), snap("r3_power_menu", "The same, landscape")) +
    row(col(1264, head("SAVING THE BATTERY (SETTINGS › UNIT › POWER)"),
            table(["", "When", "What happens", "Back"], [
                ["Idle", "After the idle timeout (default 5 min) with no touch, button or movement",
                 "The screen and Wi-Fi turn off; the sensor keeps running, so the level is right at once on waking",
                 "A touch, the button, the power key, or picking the unit up. The touch that wakes it does nothing "
                 "else"],
                ["Sleep", "After the sleep timeout (default 5 h) while idle", "The unit switches off",
                 "The power key: a full start, about 3 s"],
                ["Low battery", "On battery, at 5% or less and under 3.6 V", "The unit switches off cleanly",
                 "Charge it"],
            ], widths=[110, 300, 420, None]),
            note("A running timer, a Kestrel pull waiting for the Kestrel, an update or a calibration keeps the "
                 "unit awake.")))
)

B2 = dict(file="3.1_level", title="The level", inner=title(
    "The level",
    "The whole screen says whether the rifle is level: one colour when it is, the leaning side's colour when it "
    "is not. Four ways to draw it, chosen in Settings › Screen.") +
    row(col(280, head("LEVEL"), snap("r2_layer_bg0")), col(280, head("BLOCK"), snap("r2_layer_bg1")),
        col(280, head("CHEVRONS"), snap("r2_layer_bg2")), col(280, head("OFF"), snap("r2_layer_bg3"))) +
    row(col(280, note("<b>Level:</b> the screen in the cant's colour, its edge sloping with the cant and moving "
                      "with the pitch (the two gains on the page).", 0)),
        col(280, note("<b>Block:</b> three blocks. Level: the centre is green. Leaning: the centre and the side "
                      "it leans to; far over, only that side.", 0)),
        col(280, note("<b>Chevrons:</b> stripes that point and move the way to turn the rifle, faster the further "
                      "it leans. Level: the whole screen green.", 0)),
        col(280, note("<b>Off:</b> black, only the angle box and what the foreground shows.", 0)), top=8) +
    row(col(456, head("LANDSCAPE"), snap("r3_layer_bg1", "Block")),
        col(456, head("&nbsp;"), snap("r3_layer_bg2", "Chevrons")),
        col(280, head("THE ANGLE BOX"),
            note("The cant in whole degrees, minus to the left; “--” until the first reading.", 0),
            note("<b>Hold</b> it to set the zero (board 2.5)."),
            note("The colours: <b>light blue</b> leaning left, <b>amber</b> leaning right, <b>light green</b> level "
                 "(within the threshold), the defaults. It leaves level only 0.1° past the threshold, so it does not "
                 "flicker at the edge."))) +
    row(col(280, head("BEFORE THE FIRST READING"), snap("r2_level_first")),
        col(280, head("LEVEL"), snap("r2_level_levelled")),
        col(632, head("&nbsp;"),
            note("<b>“--”</b> in the box until the first reading.", 0),
            note("<b>Level:</b> within the threshold the Level and Chevrons backgrounds fill the screen with the "
                 "levelled colour; Block lights its centre."))) +
    row(col(1264, note("<b>Its settings</b> are in Settings › Screen (board 3.6): the foreground, the background, "
                       "the threshold, the gains and the colours.", 0)))
)

B3 = dict(file="3.2_foregrounds", title="What the level shows over its colour", inner=title(
    "What the level shows over its colour",
    "The foreground: what sits over the level's colour. Chosen in Settings › Screen › Foreground; it decides what "
    "a tap does and which screens can be reached.") +
    row(col(280, head("MATCH (THE DEFAULT)"), snap("r2_layer_fg0")), col(280, head("DOPE"), snap("r2_layer_fg2")),
        col(280, head("STREAM (BOARD 3.3)"), snap("r2_stream_live")), col(280, head("OFF"), snap("r2_layer_fg1"))) +
    row(col(280, note("<b>Match:</b> the current target from the dope card (its letter, range and the next "
                      "target), its elevation (U up, D down) and wind (L or R, “/ gust”), and the timer's bar when "
                      "one is armed (board 3.5).", 0)),
        col(280, note("<b>Dope:</b> the card as rows, five in portrait, four in landscape; the current target "
                      "outlined in white. Targets from the Kestrel show their range.", 0)),
        col(280, note("<b>Stream:</b> the Kestrel's live solution, read about once a second over Bluetooth. "
                      "Never changes the dope card.", 0)),
        col(280, note("<b>Off:</b> only the angle box.", 0)), top=8) +
    row(col(456, head("LANDSCAPE"), snap("r3_layer_fg0", "Match")),
        col(456, head("&nbsp;"), snap("r3_layer_fg2", "Dope")),
        col(280, head("&nbsp;"), note("Mils for holds, metres for range, everywhere on the unit.", 0))) +
    row(col(1264, head("WHAT A TOUCH DOES, AND WHERE YOU CAN GO"),
            table(["Foreground", "Tap", "Hold", "Swipe to"], [
                ["Match", "The band: next target. The timer's bar or time: start, pause, continue. Anywhere else "
                          "while a timer is armed: start it", "The band: previous target. The timer: arm it again "
                                                              "with its full time", "Timer, dope card, Settings"],
                ["Dope", "Next target (wraps round the card)", "Previous target", "Dope card, Settings"],
                ["Stream", "Nothing", "Nothing", "Settings"],
                ["Off", "Nothing", "Nothing", "Settings"],
            ], widths=[110, 470, 330, None]),
            note("The hardware button works the timer as a tap and a hold on its bar do. With “Next target on "
                 "a shot” on (Settings › Stage), a shot steps to the next target, stopping at the last. Choosing "
                 "another foreground disarms a timer.")))
)

B4 = dict(file="3.3_kestrel_stream", title="The Kestrel's live solution: Stream", inner=title(
    "The Kestrel's live solution: Stream",
    "With the Stream foreground the unit shows the Kestrel's own solution as it changes, read over Bluetooth "
    "about once a second.") +
    row(col(280, head("LIVE"), snap("r2_stream_live")),
        col(456, head("LIVE, LANDSCAPE"), snap("r3_stream_live"),
            note("Where Match's band is, its numbers in Match's place and rows (board 3.2), so changing the foreground "
                 "moves nothing: in orange the Kestrel's gun name (“Live” if it has none), the range under it (beside "
                 "it in landscape); the elevation, large (U2.2, D0.5); the wind, L or R, “/ gust” (the Kestrel's second "
                 "wind hold). Mils and metres. With no timer, the name takes the timer bar's place.")),
        col(280, head("WAITING"), snap("r2_stream_lost"),
            note("With no numbers, the state takes the band's first line. The unit shows itself to the Kestrel and "
                 "waits; the Kestrel connects again by itself.")),
        top=32) +
    row(col(592, head("SET IT UP ONCE"),
            '<ol class="steps">'
            '<li>On the unit: Settings › Kestrel › Kestrel: <b>HUD (Device mode)</b>. The page shows this unit\'s '
            'HUD name, <b>HUD-</b> and its 7-digit number.</li>'
            '<li>On the unit: Settings › Screen › Foreground: <b>Stream</b>. The unit can be found only now (or '
            'during a pull).</li>'
            '<li>On the Kestrel: Bluetooth › Conct = <b>Device</b> › <b>HUD Connect</b> › Name › New, and pick '
            'the unit\'s HUD name.</li>'
            '</ol>',
            note("After that, choosing Stream is all it takes: the Kestrel connects within seconds. After an idle "
                 "the first reading is back about 3 s after waking.")),
        col(636, head("WHAT IT CANNOT DO"),
            note("<b>No touch</b> on the Stream screen does anything. <b>A pull is refused</b> while Stream is on "
                 "(“Not while Stream is on”). <b>One Bluetooth link:</b> the Kestrel cannot hold a rangefinder and "
                 "the unit at once. Only in HUD mode, not Phone mode.", 0))) +
    row(col(1264, head("WHAT THE LINE SAYS"),
            table(["On screen", "Means"], [
                ["Starting Bluetooth", "The unit is turning its Bluetooth on"],
                ["Waiting for the Kestrel (HUD-8626470)", "Shown to the Kestrel, waiting for it to connect"],
                ["Kestrel connected", "Linked; the first solution is on its way"],
                ["Live (or the gun's name)", "Solutions are arriving"],
                ["Asleep", "The unit is idle: Bluetooth is off until it wakes"],
            ], widths=[420, None]),
            note("Anything else on the line: board 4.1.")))
)

B5 = dict(file="3.4_dope_card", title="The dope card", inner=title(
    "The dope card",
    "The holds for each target of a stage, below the level: pulled from the Kestrel or entered by hand. In mils, "
    "with the range in metres for targets from the Kestrel.") +
    row(col(456, head("THE CARD"), snap("r3_tile_dope", "The top of the card: two rows to a screen"),
            note("<b>A row per target</b> (A, B, C… or 1, 2, 3…, Settings › Stage), as many as the card size (10, 12 "
                 "or 15): the name and range, then <b>Elevation</b> (U up, D down) and <b>Wind</b> (L or R; “Wind / 0.9” when the "
                 "Kestrel gave a gust). An empty target shows “-”."),
            note("The <b>Pull</b> row on top shows while Settings › Kestrel is not Off, or a planning station is linked.")),
        col(280, head("&nbsp;"), snap("r2_dope_end", "The end of the card: Clear all")),
        col(456, head("CHANGING A HOLD"), snap("r3_value_editor", "Tap a cell"),
            note("Minus and plus by 0.1 mil, hold to repeat (faster after ten), Done. A new target starts from the "
                 "one before it. Changing the wind by hand clears the gust."))) +
    row(col(280, head("FROM THE KESTREL: PULL"), snap("r2_pull_editor", "Pull: how many targets")),
        col(456, head("&nbsp;"), snap("r3_dope_pulling", "A pull on its way"),
            note("<b>Pull</b> asks how many targets (“A to E”), then reads them; leaving the screen pulls nothing. "
                 "While it runs, Pull is grey with orange words: a tap does nothing then."),
            note("<b>HUD mode:</b> the Kestrel on and in HUD Connect. <b>Phone mode:</b> the Kestrel in its normal "
                 "Bluetooth mode, the phone app closed. About 10 to 13 s for 10 targets."),
            note("A pull replaces targets 1 to 10 (those not pulled are emptied); 11 to 15 stay. A failed pull "
                 "leaves the card as it was.")),
        col(456, head("CLEARING"), snap("r3_confirm_clear", "Hold a row: clear it"),
            note("<b>Hold a row</b> to clear that target; the red <b>Clear all</b> row at the end clears the card. "
                 "Each asks first, with a red Clear and a Cancel."))) +
    row(col(280, head("FROM THE STATION: PULL"), snap("r2_dope_station", "A stage it sent")),
        col(280, head("&nbsp;"), snap("r2_dope_station_on", "On the card")),
        col(280, head("LINKED ONCE"), snap("r2_station", "Settings › Station")),
        col(280, head("&nbsp;"), snap("r2_station_asks", "Its question"))) +
    row(col(1264, note("<b>A planning station</b> sends a stage; the line over Pull says which, its targets and its time, "
                       "and <b>Pull</b> puts it on the card at once. All the card's targets are replaced, those past the stage's "
                       "emptied. <b>Sent again</b> means its holds changed: the card keeps the old ones until Pull.", 0),
            note("With a Kestrel on as well there is one Pull: a stage sent and never pulled comes first, then the Kestrel's "
                 "targets."),
            note("<b>To link it,</b> open Settings › Station and keep it open, pick this unit's name on the station (its "
                 "Settings, Links), and answer Link here. From then on the two connect by themselves while both are awake.")),
        top=16) +
    row(col(1264, head("WHAT THE PULL LINE SAYS"),
            table(["On screen", "Means"], [
                ["No pull yet", "Nothing pulled since the unit started"],
                ["Starting Bluetooth → Waiting for the Kestrel (HUD-…) → Connected → Authenticating → Reading "
                 "target 3/5 → Disconnecting", "A pull on its way"],
                ["Read 5 targets in 9.4 s", "Done: the card has them"],
                ["Stage 4, sent again", "The station sent this stage once more: Pull takes the new holds"],
                ["Nothing sent yet: Station connected, or Station not in reach", "The station is linked and has sent no stage"],
                ["13 targets, the card has 12", "The stage needs a larger card: Settings › Stage › Card size"],
            ], widths=[560, None]),
            note("Anything else on the line: board 4.1.")))  +
    row(col(1264, note("<b>Its settings</b> are in Settings › Stage (board 3.6): Target names, Card size and Next "
                       "target on a shot.", 0)))
)

B6 = dict(file="3.5_timer", title="The stage timer", inner=title(
    "The stage timer",
    "A countdown for the stage, shown as a bar on the level and announced by beeps. Three presets, above the "
    "level. It needs the Match foreground.") +
    row(snap("r2_timer_tile_armed", "1:30 armed: tap it again to put it away"),
        snap("r2_timer_armed", "Back on the level, armed"), snap("r3_timer_armed", "The same, landscape")) +
    row(snap("r2_timer_running", "Running"), snap("r2_timer_paused", "Paused: grey"),
        snap("r2_timer_last", "The last 10 s: red"), snap("r2_timer_end", "The end: a tap arms it again")) +
    row(col(600, head("ARM, START, STOP"),
            note("<b>Tap a preset:</b> the timer is armed with it and the level comes back, with the full bar. "
                 "<b>Tap it again</b> on the timer screen to put the timer away.", 0),
            note("<b>Start:</b> a tap on the bar or the time, a tap anywhere else on the level, the hardware "
                 "button, or the first shot (with Start timer on a shot). A tap on the bar pauses and continues; "
                 "<b>hold</b> arms it again with its full time. At the end a tap arms it again without starting."),
            note("<b>Hold a preset</b> to change its time: minus and plus by the timer step, up to 10:00, Done. "
                 "A running timer keeps the unit awake.")),
        col(628, head("THE BAR AND THE BEEPS"),
            table(["When", "Bar", "Beeps"], [
                ["Armed, running", "Orange, shrinking with the time left", "Start: 2 short"],
                ["30 s, 20 s, 10 s left", "", "3, 2, 1"],
                ["Last 10 s", "Red", "One short at 5, 4, 3 and 2 s; one long at 1 s"],
                ["Paused", "Grey", ""],
                ["The end", "Red", ""],
            ], width=628, widths=[180, 230, None]),
            note("A warning sounds only if the preset is longer than it."))) +
    row(col(280, head("HOLD A PRESET"), snap("r2_timer_editor", "Its time, by the timer step")),
        col(280, head("A STATION'S STAGE"), snap("r2_timer_stage", "Its time, first of the four")),
        col(628, head("&nbsp;"),
            note("While the card holds a stage from the planning station (board 3.4), <b>its time</b> is offered first; tap it "
                 "as a preset. Pull never arms the timer. Your three presets stay as they are.", 0),
            note("<b>Its settings</b> are in Settings › Stage (board 3.6): Timer step, the step a preset changes by, "
                 "and Start timer on a shot.")))
)

TREE_CSS = """<style>
.tr{font-family:Inter,sans-serif}
.tr .top{display:inline-block;padding:6px 16px;border-radius:999px;background:#2c2c30;color:#fff;font-size:17px;
  font-weight:600}
.tr ul{list-style:none;margin:0;padding:0 0 0 22px}
.tr>ul{padding-left:18px}
.tr li{position:relative;padding:4px 0 4px 22px;font-size:15px;line-height:20px;color:#f0f0f0}
.tr li::before{content:"";position:absolute;left:0;top:0;bottom:0;border-left:2px solid #48484c}
.tr li:last-child::before{bottom:auto;height:14px}
.tr li::after{content:"";position:absolute;left:0;top:14px;width:16px;border-top:2px solid #48484c}
.tr li.if::after{border-top:2px dashed #6a6a6e}
.tr .c{color:#8e8e93;font-size:13px;margin-left:8px}
.tr .c b{color:#ff9800;font-weight:500}
.tr .root{font-size:18px;font-weight:600;color:#ff9800}
.tr .page{color:#ff9800;font-weight:600}
.tr .info{color:#8e8e93;font-style:italic}
.tr .reset{color:#ff6e6e}
.tr .warn::before{content:"⚠";color:#ffb300;margin-right:6px}
.tr .found{color:#ff9800;border:1px dashed #ff9800;border-radius:6px;padding:0 6px}
.legend{display:flex;gap:26px;flex-wrap:wrap;font-family:Inter,sans-serif;font-size:13px;color:#a8a8ad;margin-top:10px}
.legend span b{color:#f0f0f0;font-weight:500}
</style>"""


def ch(*options, d=None, note=None):
    """A row's choices, its default in orange (d), or a note."""
    out = " · ".join(f"<b>{o}</b>" if o == d else o for o in options)
    return f'<span class="c">{out}{"; " + note if note and out else note or ""}</span>'


def n(label, choices="", *kids, k="", cond=False):
    """One node: a row (k: root, page, info, reset, warn, found), its choices, the page it opens (kids)."""
    lab = f'<span class="{k}">{label}</span>' if k else label
    sub = f'<ul>{"".join(kids)}</ul>' if kids else ""
    return f'<li{" class=\"if\"" if cond else ""}>{lab}{choices}{sub}</li>'


def tree(top, *nodes):
    return f'<div class="tr"><span class="top">{top}</span><ul>{"".join(nodes)}</ul></div>'


ON_OFF = ("On", "Off")
LEFT_TREE = tree(
    "Settings",
    n("Update available", ch(note="only when a newer firmware is found: opens the offer"), k="found", cond=True),
    n("Screen", ch(note="Match, 100%"),
      n("Foreground", ch("Match", "Dope", "Stream", "Off", d="Match")),
      n("Background", ch("Level", "Block", "Chevrons", "Off", d="Level")),
      n("Roll display gain", ch(note="<b>1.0 x</b>, 1.0 to 2.0; with the Level background"), cond=True),
      n("Pitch display gain", ch(note="<b>0.1 x</b>, 0.1 to 1.0; with the Level background"), cond=True),
      n("Level threshold", ch(note="<b>1.0°</b>, 0.5 to 2.0°; with any background"), cond=True),
      n("Brightness", ch("50%", "60%", "70%", "80%", "90%", "100%", d="100%")),
      n("Rotation", ch("0°", "90°", "180°", "270°", d="180°")),
      n("Skin", ch("Standard", "Claude", "DeepSeek", d="Standard",
                   note="asks first; the unit restarts in it, the level in its colours")),
      n("Colours", "",
        n("Left tilt", ch(note="<b>Light blue</b>, of 28 colours")),
        n("Right tilt", ch(note="<b>Amber</b>")),
        n("Levelled", ch(note="<b>Light green</b>")),
        n("Foreground", ch(note="<b>Black</b>")), k="page"),
      n("Reset Screen", ch(note="asks first"), k="reset"), k="root"),
    n("Stage", ch(note="Timer 5 s, 12 targets"),
      n("Timer step", ch("5 s", "10 s", "15 s", d="5 s")),
      n("Start timer on a shot", ch(*ON_OFF, d="On")),
      n("Target names", ch("A, B, C", "1, 2, 3", d="A, B, C")),
      n("Card size", ch("10", "12", "15 targets", d="12")),
      n("Next target on a shot", ch(*ON_OFF, d="Off")),
      n("Shot sensitivity", ch(note="<b>10 m/s²</b>, 1 to 100; how hard a shot must be")),
      n("Reset Stage", ch(note="asks first; the presets back to 1:30, 2:00, 1:00, the targets stay"), k="reset"),
      k="root"),
    n("Kestrel", ch(note="HUD-8626470"),
      n("Kestrel", ch("Off", "HUD (Device mode)", "Phone mode", d="Off")),
      n("How to pair", ch(note="HUD: the steps on the Kestrel"), n("The steps", k="info"), k="page", cond=True),
      n("This unit's HUD name", ch(note="HUD"), k="info", cond=True),
      n("Find Kestrels nearby", ch(note="Phone mode"), n("The Kestrels heard; tap yours", k="info"), k="page",
        cond=True),
      n("Your Kestrel", ch(note="Phone mode"), k="info", cond=True),
      n("Reset Kestrel", ch(note="asks first; it turns off and forgets the Kestrel picked"), k="reset"),
      k="root"),
    n("Station", ch(note="Not linked"),
      n("How to link it", ch(note="while none is linked; the unit is found only with this page open"), k="info", cond=True),
      n("The station", ch(note="its name; Connected or Not in reach"), k="info", cond=True),
      n("Forget", ch(note="asks first"), k="reset", cond=True),
      k="root"))

RIGHT_TREE = tree(
    "Settings, continued",
    n("Calibrate", ch(note="Compass not done"),
      n("Level zero", ch(note="+0.4°: set by holding the angle box on the level"), k="info"),
      n("Compass", ch(note="Not calibrated"),
        n("Calibrate", ch(note="the routine, boards 2.2 to 2.4")),
        n("Calibrated or not, the field now, the accuracy now", k="info"), k="page"), k="root"),
    n("Unit", ch(note="Connected, v1.4.1"),
      n("Wi-Fi", ch(note="Connected"),
        n("Wi-Fi", ch(*ON_OFF, d="On")),
        n("Set-up QR code", ch(note="while it has no network"), cond=True),
        n("Status, network name, address", k="info"),
        n("Forget network", ch(note="once it has one; asks first"), k="reset", cond=True), k="page"),
      n("Power", ch(note="Idle 5 min, sleep 5 h"),
        n("Battery, USB, system, board", k="info"),
        n("Idle timeout", ch("Never", "1 min", "5 min", "10 min", "10 s", d="5 min")),
        n("Sleep timeout", ch("Never", "1 h", "2 h", "5 h", "1 min", d="5 h")),
        n("USB current limit", ch("100", "500", "900", "1000", "1500", "2000 mA", d="1000"), k="warn"),
        n("Charge current", ch(note="<b>500 mA</b>, 100 to 1000 mA"), k="warn"),
        n("Charge voltage", ch("4.0", "4.1", "4.2", "4.35", "4.4 V", d="4.2"), k="warn"),
        n("Reset Power", ch(note="asks first"), k="reset"), k="page"),
      n("Version and update", ch(note="v1.4.1"),
        n("Update available", ch(note="when found"), k="found", cond=True),
        n("Check for update", ch(note="where the check stands, below")),
        n("Version, build, slots", k="info"), k="page"),
      n("Developer", ch(note="Log, remote control, sensor"),
        n("Log level", ch("None", "Error", "Warn", "Info", "Debug", "Verbose", d="Info")),
        n("USB remote control", ch(*ON_OFF, d="On")),
        n("Wi-Fi remote control", ch(*ON_OFF, d="Off"), k="warn"),
        n("Game rotation", ch(*ON_OFF, d="On"), k="warn"),
        n("Linear accel", ch(*ON_OFF, d="On"), k="warn"),
        n("Rotation vector", ch(*ON_OFF, d="On"), k="warn"),
        n("Factory calibration", ch(note="the sensor's, at the factory; board 6.1")),
        n("Reset Developer", ch(note="asks first"), k="reset"), k="page"), k="root"))

LEGEND = ('<div class="legend">'
          '<span><b>A line</b>: a tap opens it</span>'
          '<span><b>Orange name</b>: a page</span>'
          '<span><b>a · b · c</b>: its choices, <span style="color:#ff9800">the default</span> in orange</span>'
          '<span><b>Dashed</b>: shown only when it applies</span>'
          '<span><b style="color:#ffb300">⚠</b>: asks first, it can do harm</span>'
          '<span><b style="color:#ff6e6e">Red</b>: asks first, it cannot be undone</span>'
          '<span><i>Grey</i>: information</span></div>')


B7 = dict(file="3.6_settings", title="Settings", inner=TREE_CSS + title(
    "Settings",
    "Six rows, each named by what you came to do; under each, everything that belongs to it. Every change is kept "
    "the moment it is made: there is no Save.") +
    row(col(1264, LEGEND), top=20) +
    row(col(640, LEFT_TREE), col(588, RIGHT_TREE), top=24) +
    row(col(1264, head("A ⚠ ROW ASKS FIRST")), top=40) +
    row(snap("r2_power_careful", "Power: the charge rows, marked ⚠"),
        snap("r2_careful_voltage", "Changed away from its default"), snap("r2_careful_remote", "The same for a switch"),
        col(316, note("A row marked ⚠ can do harm when it is set wrong. Changing it asks first and says what could "
                      "go wrong; <b>Cancel</b> keeps the value it had.", 0),
            note("Going back to its default never asks.")), top=12)
)

B8 = dict(file="5.1_updating", title="Updating the firmware", inner=title(
    "Updating the firmware",
    "The unit looks for a newer firmware when Wi-Fi connects at start, and whenever you ask. You choose when to "
    "install it; an update that fails leaves the unit as it was.") +
    row(col(1264, head("LOOKING FOR ONE (SETTINGS › UNIT › VERSION AND UPDATE)")), top=32) +
    row(snap("r2_check_running", "Checking, the seconds counting"), snap("r2_check_none", "Nothing newer"),
        snap("r2_hub_update", "Found: on top of Settings"), top=12) +
    row(col(628, table(["When", "The row says", "Then"], [
            ["A tap", "Checking… 1 s, 2 s…", "The unit looks for a newer firmware"],
            ["A newer firmware", "v1.5.0 found", "The offer opens; Update available tops Settings"],
            ["Nothing newer", "Up to date", ""],
            ["Wi-Fi joining", "Waiting for Wi-Fi…", "It checks once Wi-Fi has joined"],
        ], width=628, widths=[150, 190, None]),
        note("Anything else on the row: board 4.1.")),
        col(600, note("The unit looks once by itself, when Wi-Fi connects at start. <b>Check for update</b> looks "
                      "again whenever you tap it: the row answers at once, and the seconds count while it waits.", 0),
            note("The same page shows the firmware running, when it was built, and the slot beside it: the "
                 "firmware an update replaces.")), top=20) +
    row(col(280, head("THE OFFER"), snap("r2_ota_offer_normal", "From the row, or found by Check for update")),
        col(280, head("&nbsp;"), snap("r2_ota_offer", "Important: offered as soon as it is found")),
        col(632, head("&nbsp;"),
            note("The offer names the firmware and shows its release note. <b>Install</b> downloads and installs it. "
                 "<b>Cancel</b> closes the offer; <b>Update available</b> stays at the top of Settings until it is "
                 "installed.", 0),
            note("An <b>important</b> update does not wait for a tap: its offer opens over whatever is on the "
                 "screen."))) +
    row(col(280, head("INSTALLING"), snap("r2_ota_progress", "The amount read under the bar")),
        col(280, head("&nbsp;"), snap("r2_ota_installed", "Installed: Restart runs it")),
        col(632, head("&nbsp;"),
            note("Installing shows each step: <b>Connecting</b>, <b>Preparing</b>, <b>Downloading</b>, "
                 "<b>Checking</b>. Keep the unit near its Wi-Fi until it ends.", 0),
            note("<b>Restart</b> runs the new firmware. An update that fails leaves the firmware the unit has "
                 "(board 4.1).")))
)

B_SETUP = dict(file="1.1_setting_up", title="Setting up", inner=title(
    "Setting up",
    "A new unit: charge it, and give it a Wi-Fi network for its updates. A Kestrel is optional: pair it only if you "
    "use one.") +
    row(col(1264, head("CHARGE IT"),
            note("Charge the unit over its USB cable before the first use; it works while it charges. A short press "
                 "of the power key turns it on, on the level (board 0.1). Settings › Unit › Power shows the "
                 "battery.", 0))) +
    row(col(280, head("WI-FI, NOT SET UP"), snap("r2_wifi_setup")),
        col(280, head("SET-UP QR CODE"), snap("r2_wifi_qr", "The unit shows its own code")),
        col(632, head("A NETWORK FOR THE UNIT"),
            note("A new unit has no network. <b>Settings › Unit › Wi-Fi › Set-up QR code</b> shows a code for the set-up "
                 "app on a phone, which gives the unit the network's name and password. The unit uses it to look "
                 "for updates (board 5.1).", 0),
            note("Once it has a network the page says “The unit has its Wi-Fi network. Forget network to set it "
                 "up again.”"),
            table(["Status", "Means"], [
                ["provisioning", "Waiting for the set-up app"],
                ["connecting, connected", "Joining its network, joined"],
            ], width=632, widths=[250, None]),
            note("Any other status: board 4.1."))) +
    row(col(280, head("HUD MODE: HOW TO PAIR"), snap("r2_how_to_pair")),
        col(280, head("PHONE MODE"), snap("r2_kestrel_phone")),
        col(280, head("KESTRELS NEARBY"), snap("r2_kestrel_nearby", "Each Kestrel by its own name"))) +
    row(col(600, head("A KESTREL, IF YOU USE ONE"),
            note("<b>Optional.</b> Without one, leave Settings › Kestrel Off: everything else works, and the dope card "
                 "is entered by hand (board 3.4). A Kestrel adds <b>Pull</b>, the card read from it, and <b>Stream</b>, "
                 "its live solution (board 3.3). It talks to the unit one of two ways.", 0),
            note("<b>HUD (Device mode):</b> the Kestrel connects to the unit. Pair once, on the Kestrel, with this "
                 "unit's HUD name (board 3.3). Needed for Stream."),
            note("<b>Phone mode:</b> the unit connects to the Kestrel, as its phone app does. <b>Find Kestrels "
                 "nearby</b> searches about 8 s and lists what it hears with its signal; tap yours, and it is "
                 "<b>Picked</b>. The Kestrel in its normal Bluetooth mode, the phone app closed.")))
)

B_RIFLE = dict(file="2.5_on_the_rifle", title="On the rifle: rotation and zero", inner=title(
    "On the rifle: rotation and zero",
    "Mount the unit, turn its screen to read upright from behind the rifle, then set the level's zero with the "
    "rifle level.") +
    row(col(280, head("ROTATION (SETTINGS › SCREEN)"), snap("r2_rotation")),
        col(456, head("&nbsp;"), snap("r3_layer_fg0", "270°: landscape")),
        col(456, head("TURN THE SCREEN"),
            note("<b>Rotation</b> turns the screen to the way the unit sits on the rifle: 0° and 180° portrait, 90° "
                 "and 270° landscape. Pick the one that reads upright from behind the rifle; the default is "
                 "180°.", 0),
            note("Set the rotation first, then the zero."))) +
    row(col(280, head("SET THE ZERO"), snap("r2_level_hint", "A tap on the angle box")),
        col(280, head("&nbsp;"), snap("r2_level_zero_set", "A hold: this cant is now 0°")),
        col(280, head("&nbsp;"), snap("r2_calibrate_zero", "Settings › Calibrate")),
        col(316, head("&nbsp;"),
            note("Level the rifle on a rest, with a level on the scope's turret or the reticle on a plumb line.", 0),
            note("<b>Hold the angle box</b> until it says “Zero set”: the cant it reads now is 0°. A tap alone only "
                 "says “Hold to set zero”."),
            note("Settings › Calibrate shows the zero; Reset Screen keeps it. Set it again whenever the unit is "
                 "moved on the rifle.")))
)

def trouble(rows):
    return table(["What you see", "What it means", "What to do"], rows, widths=[340, 420, None])


B_TROUBLE = dict(file="4.1_when_something_goes_wrong", title="When something goes wrong", inner=title(
    "When something goes wrong",
    "What the unit says when something is not right, what it means, and what to do. Look for the words on the "
    "screen.") +
    row(col(1264, head("THE UNIT"), trouble([
        ["It does not answer a touch or the button", "It has stopped", "Hold the power key 10 s: the unit restarts"],
        ["A black screen; a touch wakes it", "It was idle: the screen was off to save the battery",
         "Nothing; the idle time is in Settings › Unit › Power"],
        ["A black screen; nothing wakes it", "It is asleep, or switched off on a low battery",
         "Press the power key; if it does not start, charge it"],
        ["The level reads a cant on a level rifle", "The zero is off: the unit moved on the rifle",
         "Set the zero again (board 2.5)"],
    ]))) +
    row(col(1264, head("THE KESTREL: STREAM"), trouble([
        ["Waiting for the Kestrel (HUD-…), for long", "The Kestrel is off, not in HUD Connect, or paired with "
                                                       "another unit",
         "On the Kestrel: Bluetooth › Conct = Device › HUD Connect, this unit's HUD name (board 3.3)"],
        ["Kestrel has no solution now", "A value is being edited on the Kestrel, or its gun is off",
         "Finish the edit on the Kestrel"],
        ["Kestrel is not answering; grey numbers", "The link is there but nothing new comes; the numbers are "
                                                   "cleared after 30 s", "Bring the Kestrel closer; it comes back "
                                                                         "by itself"],
        ["Stream needs Kestrel mode HUD", "Settings › Kestrel is not on HUD (Device mode)",
         "Settings › Kestrel › Kestrel: HUD (Device mode)"],
        ["Not while Wi-Fi is being set up / Not while updating", "Bluetooth waits for them", "Let them finish"],
        ["Bluetooth did not start / Advertising failed", "The unit tries again every 5 s",
         "Wait; if it stays, Reboot from the Power menu"],
    ]))) +
    row(col(1264, head("THE KESTREL: PULL"), trouble([
        ["Kestrel not found: on, in HUD Connect, this unit paired?", "HUD mode: nothing connected within 60 s",
         "On the Kestrel: HUD Connect with this unit's HUD name; pull again"],
        ["Kestrel not found: on, normal Bluetooth mode, phone app closed?", "Phone mode: the Kestrel did not answer",
         "Close the phone app, the Kestrel in its normal Bluetooth mode; pull again"],
        ["Pick your Kestrel on the Kestrel page", "Phone mode with no Kestrel picked",
         "Settings › Kestrel › Find Kestrels nearby, and tap yours"],
        ["Not while Stream is on", "Stream holds the Bluetooth", "Choose another foreground, then pull"],
    ]), note("A pull that fails leaves the dope card as it was."))) +
    row(col(1264, head("THE COMPASS"), trouble([
        ["Strong field", "Something magnetic is close while it calibrates; bearings may be off",
         "Move to where the gauge reads Clear and Try again; Save only where no better spot can be had"],
        ["Did not settle", "The compass is still unsure after the moves: most often a turn not all the way round",
         "Try again, each move all the way round, a little slower"],
        ["Not steady", "The field changed as it turned: it passed near something magnetic",
         "Move away from it and Try again"],
        ["Calibrate says Field off the recorded", "The unit itself has changed: a magnet near it, a knock, a repair",
         "Calibrate again"],
        ["No bearing for a moment", "Something magnetic is near: a vehicle, a steel barricade",
         "Move away; it comes back by itself"],
    ]), note("A calibration that does not pass keeps the one the unit had, unless you Save it at Strong field."))) +
    row(col(1264, head("WI-FI AND UPDATES"), trouble([
        ["Wi-Fi status: disconnected", "It lost its network; it keeps trying for a while",
         "Bring it within reach of the network"],
        ["Wi-Fi status: provision expired, connect expired", "The time ran out: the radio is off",
         "Settings › Unit › Wi-Fi: switch Wi-Fi on"],
        ["Check for update says Wi-Fi is off", "Wi-Fi is switched off", "Settings › Unit › Wi-Fi: switch it on"],
        ["Check for update says Wi-Fi not set up", "The unit has no network", "Set it up (board 1.1)"],
        ["Check for update says No answer: try again", "Nothing answered the check",
         "Make sure the network reaches the internet; tap it again"],
        ["Update failed", "The download or the check stopped; the unit keeps its firmware",
         "Tap Restart: the unit finds the update again"],
        ["The update to … did not start: back on …", "The new firmware stopped, or could not get online, "
                                                     "in its first minutes: the unit went back to the one before",
         "Nothing: that update is not offered again; a later one is"],
    ]))) +
    row(snap("r2_stream_stale", "Stream: not answering"), snap("r2_check_failed", "The check: nothing answered"),
        snap("r2_ota_failed", "The update failed"), snap("r2_fell_back", "Back on the firmware before")) 
)

B_DEV = dict(file="6.1_developers", title="For developers", inner=title(
    "For developers",
    "The Developer page and the sensor's factory calibration. A unit in use needs neither.") +
    row(col(280, head("SETTINGS › UNIT › DEVELOPER"), snap("r2_developer")),
        col(280, head("&nbsp;"), snap("r2_developer_more", "The end of the page")),
        col(632, head("&nbsp;"),
            note("<b>Log level</b>: how much the unit writes to its log.", 0),
            note("<b>USB remote control</b> and <b>Wi-Fi remote control</b>: commands from a computer, over the USB "
                 "cable or the network. With Wi-Fi remote control on, anyone on the network can control the unit: "
                 "leave it off when you are done."),
            note("<b>The sensor's reports</b>: Game rotation feeds the level, Linear accel the shots, Rotation vector "
                 "the compass. Each is marked ⚠: switched off, what it feeds stops."))) +
    row(col(280, head("FACTORY CALIBRATION"), snap("r2_cal_intro")), col(280, head("&nbsp;"), snap("r2_cal_place")),
        col(280, head("&nbsp;"), snap("r2_cal_turn")), col(280, head("&nbsp;"), snap("r2_cal_pass"))) +
    row(col(1264, note("Once per unit, at the factory, on a flat, firm surface: it finds how the sensor sits in the "
                       "case. Stand the unit on its bottom edge (the orange bar), hands off until it beeps; turn it "
                       "around on the same edge until the ring shows 0°; turn it back. The ring is grey while it "
                       "turns and orange while it holds still. <b>Pass</b> shows the offset, the surface's own tilt "
                       "and the repeat; <b>Save</b> keeps it and clears the rifle zero (set it again, board 2.5). A "
                       "repeat too large asks for it again.", 0)))
)

BOARDS = [B1, B_SETUP, B_RIFLE, B2, B3, B4, B5, B6, B7, B_TROUBLE, B8, B_DEV]
