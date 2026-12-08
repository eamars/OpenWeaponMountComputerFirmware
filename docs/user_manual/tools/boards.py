"""The user manual's boards: the screens drawn as a design guide, from firmware v1.4.1 in its default settings."""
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

B1 = dict(file="01_at_a_glance", title="The unit at a glance", inner=title(
    "The unit at a glance",
    "Four screens around the level, the power key, and how the unit saves its battery.") +
    row(col(316, head("WHERE THE SCREENS ARE"), MAP,
            note("<b>The level is home.</b> Swipe from it to the others; swipe back the opposite way. The finger "
                 "moves the way the hint says: down for the timer above, up for the dope card below, left for "
                 "Settings."),
            note("The timer and the dope card can be reached only while the level shows what needs them (board 3): "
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
    row(col(1264, head("SAVING THE BATTERY (SETTINGS › POWER)"),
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

LEVEL_ROWS = [
    ["Background", "Level, Block, Chevrons, Off", "Level"],
    ["Foreground", "Match, Dope, Stream, Off (board 3)", "Match"],
    ["Roll display gain", "1.0 to 2.0 x (Level background only)", "1.0 x"],
    ["Pitch display gain", "0.1 to 1.0 x (Level background only)", "0.1 x"],
    ["Level threshold", "0.5 to 2.0°: within it counts as level", "1.0°"],
    ["Left tilt colour", "20 colours", "Light blue"],
    ["Right tilt colour", "20 colours", "Amber"],
    ["Levelled colour", "20 colours", "Light green"],
    ["Foreground colour", "20 colours: the Level background's lower area and Block's dark blocks", "Black"],
    ["Reset Level settings", "Asks: “Reset the Level settings? The zero stays.”", ""],
]

B2 = dict(file="02_level", title="The level", inner=title(
    "The level",
    "The whole screen says whether the rifle is level: one colour when it is, the leaning side's colour when it "
    "is not. Four ways to draw it, chosen in Settings › Level.") +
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
            note("<b>Tap:</b> “Hold to set zero”. <b>Hold:</b> sets the zero here and says “Zero set”. The zero "
                 "survives Reset Level settings."),
            note("The colours: <b>light blue</b> leaning left, <b>amber</b> leaning right, <b>light green</b> level "
                 "(within the threshold), the defaults. It leaves level only 0.1° past the threshold, so it does not "
                 "flicker at the edge."))) +
    row(col(280, head("BEFORE THE FIRST READING"), snap("r2_level_first")),
        col(280, head("LEVEL"), snap("r2_level_levelled")),
        col(280, head("A TAP ON THE ANGLE BOX"), snap("r2_level_hint")),
        col(280, head("&nbsp;"),
            note("<b>“--”</b> in the box until the first reading.", 0),
            note("<b>Level:</b> within the threshold the Level and Chevrons backgrounds fill the screen with the "
                 "levelled colour; Block lights its centre."),
            note("<b>A tap</b> on the box shows “Hold to set zero” for a moment; a hold sets the zero and shows "
                 "“Zero set”."))) +
    row(col(280, head("SETTINGS › LEVEL"), snap("r2_page_Level_00")), col(280, head("&nbsp;"),
                                                                        snap("r2_page_Level_03")),
        col(632, head("ITS ROWS, TOP TO BOTTOM"), table(["Row", "Choices", "Default"], LEVEL_ROWS, width=632,
                                                        widths=[170, None, 100]),
            note("The threshold and the colours are not shown with the Off background.")))
)

B3 = dict(file="03_level_foregrounds", title="What the level shows over its colour", inner=title(
    "What the level shows over its colour",
    "The foreground: what sits over the level's colour. Chosen in Settings › Level › Foreground; it decides what "
    "a tap does and which screens can be reached.") +
    row(col(280, head("MATCH (THE DEFAULT)"), snap("r2_layer_fg0")), col(280, head("DOPE"), snap("r2_layer_fg2")),
        col(280, head("STREAM (BOARD 4)"), snap("r2_stream_live")), col(280, head("OFF"), snap("r2_layer_fg1"))) +
    row(col(280, note("<b>Match:</b> the current target from the dope card (its letter, range and the next "
                      "target), its elevation (U up, D down) and wind (L or R, “/ gust”), and the timer's bar when "
                      "one is armed (board 6).", 0)),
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
                 "recoil” on (Settings › Dope), a shot steps to the next target, stopping at the last. Choosing "
                 "another foreground disarms a timer.")))
)

B4 = dict(file="04_kestrel_stream", title="The Kestrel's live solution: Stream", inner=title(
    "The Kestrel's live solution: Stream",
    "With the Stream foreground the unit shows the Kestrel's own solution as it changes, read over Bluetooth "
    "about once a second.") +
    row(col(280, head("LIVE"), snap("r2_stream_live")),
        col(456, head("LIVE, LANDSCAPE"), snap("r3_stream_live"),
            note("Where Match's band is, its numbers in Match's place and rows (board 3), so changing the foreground "
                 "moves nothing: in orange the Kestrel's gun name (“Live” if it has none), the range under it (beside "
                 "it in landscape); the elevation, large, U or D; the wind, L or R, “/ gust” (the Kestrel's second "
                 "wind hold). Mils and metres. With no timer, the name takes the timer bar's place.")),
        col(280, head("NOT ANSWERING"), snap("r2_stream_stale"),
            note("After about 4.5 s with nothing new the numbers go grey; above them the state in a word (Waiting, "
                 "Connecting, No solution, Not answering) and their age. After 30 s they are cleared.")),
        top=32) +
    row(col(280, head("WAITING"), snap("r2_stream_lost"),
            note("With no numbers, the state takes the band's first line, on two lines if it needs them. The unit "
                 "shows itself to the Kestrel and waits; the Kestrel connects again by itself.")),
        col(456, head("SET IT UP ONCE"),
            '<ol class="steps">'
            '<li>On the unit: Settings › Kestrel › Kestrel: <b>HUD (Device mode)</b>. The page shows this unit\'s '
            'HUD name, <b>HUD-</b> and its 7-digit number.</li>'
            '<li>On the unit: Settings › Level › Foreground: <b>Stream</b>. The unit can be found only now (or '
            'during a pull).</li>'
            '<li>On the Kestrel: Bluetooth › Conct = <b>Device</b> › <b>HUD Connect</b> › Name › New, and pick '
            'the unit\'s HUD name.</li>'
            '</ol>',
            note("After that, choosing Stream is all it takes: the Kestrel connects within seconds. After an idle "
                 "the first reading is back about 3 s after waking.")),
        col(456, head("WHAT IT CANNOT DO"),
            note("<b>No touch</b> on the Stream screen does anything. <b>A pull is refused</b> while Stream is on "
                 "(“Not while Stream is on”). <b>One Bluetooth link:</b> the Kestrel cannot hold a rangefinder and "
                 "the unit at once. Only in HUD mode, not Phone mode.", 0))) +
    row(col(1264, head("WHAT THE LINE SAYS"),
            table(["On screen", "Means"], [
                ["Starting Bluetooth", "The unit is turning its Bluetooth on"],
                ["Waiting for the Kestrel (HUD-8626470)", "Shown to the Kestrel, waiting for it to connect"],
                ["Kestrel connected", "Linked; the first solution is on its way"],
                ["Live (or the gun's name)", "Solutions are arriving"],
                ["Kestrel has no solution now", "A value is being edited on the Kestrel, or its gun is off"],
                ["Kestrel is not answering", "The link is there but nothing comes back (the numbers turn grey)"],
                ["Stream needs Kestrel mode HUD", "Settings › Kestrel is not on HUD (Device mode)"],
                ["Not while Wi-Fi is being set up / Not while updating", "Bluetooth waits for those to finish"],
                ["Bluetooth did not start / Advertising failed", "Tried again every 5 s"],
                ["Asleep", "The unit is idle: Bluetooth is off until it wakes"],
            ], widths=[420, None])))
)

B5 = dict(file="05_dope_card", title="The dope card", inner=title(
    "The dope card",
    "The holds for each target of a stage, below the level: pulled from the Kestrel or entered by hand. In mils, "
    "with the range in metres for targets from the Kestrel.") +
    row(col(280, head("THE CARD"), snap("r2_tile_dope", "The top of the card")),
        col(456, head("&nbsp;"), snap("r3_tile_dope", "Landscape: two rows to a screen")),
        col(456, head("&nbsp;"),
            note("<b>A row per target</b> (A, B, C… or 1, 2, 3…, Settings › Dope), as many as the card size (10, 12 "
                 "or 15). Each row: the name and range, then <b>Elevation</b> and <b>Wind</b> (L or R; “Wind / 0.9” "
                 "when the Kestrel gave a gust). An empty target shows “-”.", 0),
            note("Portrait: the name and range over the two cells. Landscape: the name and range on the left, the "
                 "cells beside them."),
            note("The <b>Pull</b> row on top shows while Settings › Kestrel is not Off."))) +
    row(col(280, head("CHANGING A HOLD"), snap("r2_value_editor", "Tap a cell")),
        col(456, head("&nbsp;"), snap("r3_value_editor", "Landscape")),
        col(456, head("&nbsp;"),
            note("<b>Tap a cell</b> to change it: minus and plus by 0.1 mil, hold to repeat (faster after ten), "
                 "Done.", 0),
            note("A new target starts from the one before it. Changing the wind by hand clears the gust."),
            note("Portrait: the value over minus and plus, Done below. Landscape: the value over Done, plus over "
                 "minus beside them."))) +
    row(col(280, head("FROM THE KESTREL: PULL"), snap("r2_pull_editor", "Pull: how many targets")),
        col(456, head("&nbsp;"), snap("r3_dope_pulling", "A pull on its way")),
        col(456, head("&nbsp;"),
            note("<b>Pull</b> asks how many targets (“A to E”), then reads them; leaving the screen pulls nothing. "
                 "While it runs, Pull shows it is under way, in orange words on grey: a tap does nothing then.", 0),
            note("<b>HUD mode:</b> the Kestrel on and in HUD Connect. <b>Phone mode:</b> the Kestrel in its normal "
                 "Bluetooth mode, the phone app closed. About 10 to 13 s for 10 targets."),
            note("A pull replaces targets 1 to 10 (those not pulled are emptied); 11 to 15 stay. A failed pull "
                 "leaves the card as it was."))) +
    row(col(280, head("CLEARING"), snap("r2_dope_end", "The end of the card: Clear all")),
        col(456, head("&nbsp;"), snap("r3_confirm_clear", "Hold a row: clear it")),
        col(456, head("&nbsp;"),
            note("<b>Hold a row</b> to clear that target (“Clear target A?”); the <b>Clear all</b> row at the "
                 "end, in red, clears the card (“Clear all targets?”).", 0),
            note("Each asks first, with a red Clear and a Cancel: Cancel at the bottom in portrait, on the left in "
                 "landscape."))) +
    row(col(1264, head("WHAT THE PULL LINE SAYS"),
            table(["On screen", "Means"], [
                ["No pull yet", "Nothing pulled since the unit started"],
                ["Starting Bluetooth → Waiting for the Kestrel (HUD-…) → Connected → Authenticating → Reading "
                 "target 3/5 → Disconnecting", "A pull on its way"],
                ["Read 5 targets in 9.4 s", "Done: the card has them"],
                ["Kestrel not found: on, in HUD Connect, this unit paired?", "HUD mode: nothing connected within "
                                                                             "60 s"],
                ["Kestrel not found: on, normal Bluetooth mode, phone app closed?", "Phone mode: the Kestrel did "
                                                                                    "not answer"],
                ["Pick your Kestrel on the Kestrel page", "Phone mode with no Kestrel picked yet"],
                ["Not while Stream is on / Wi-Fi is being set up / updating", "Bluetooth is busy with that"],
            ], widths=[560, None]))) +
    row(col(280, head("SETTINGS › DOPE"), snap("r2_page_Dope_00")),
        col(944, head("ITS ROWS"), table(["Row", "Choices", "Default"], [
            ["Target names", "A, B, C or 1, 2, 3", "A, B, C"],
            ["Card size", "10, 12 or 15 targets: a smaller card keeps the others, hidden", "12"],
            ["Next target on recoil", "A shot steps to the next target on the level", "Off"],
            ["Reset Dope settings", "Asks: “Reset the Dope settings? The targets stay.”", ""],
        ], width=944, widths=[200, None, 100])))
)

B6 = dict(file="06_timer", title="The stage timer", inner=title(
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
                 "button, or the first shot (with Start on first shot). A tap on the bar pauses and continues; "
                 "<b>hold</b> arms it again with its full time. At the end a tap arms it again without starting."),
            note("<b>Hold a preset</b> to change its time: minus and plus by the editor step, up to 10:00, Done. "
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
    row(col(280, head("SETTINGS › TIMER"), snap("r2_page_Timer_00")),
        col(280, head("HOLD A PRESET"), snap("r2_timer_editor", "Its time, by the editor step")),
        col(628, head("ITS ROWS"), table(["Row", "Choices", "Default"], [
            ["Editor step", "5, 10 or 15 s: the step when a preset is changed", "5 s"],
            ["Start on first shot", "A shot starts (or continues) an armed timer", "On"],
            ["Reset Timer", "Asks: “Reset the Timer settings and presets?” The presets go back to 1:30, 2:00, "
                            "1:00", ""],
        ], width=628, widths=[160, None, 70])))
)

B7 = dict(file="07_settings", title="Settings", inner=title(
    "Settings",
    "One list of pages, right of the level. Every change is kept the moment it is made: there is no Save. "
    "A row that cannot be undone (a reset, forgetting the network) is red, sits at the bottom, and asks first.") +
    row(snap("r2_page_Settings_00", "The top of the list"), snap("r2_page_Settings_03"),
        snap("r2_page_Settings_06"), snap("r2_page_Settings_09", "The end")) +
    row(snap("r3_page_Settings_00", "Landscape: two rows a screen"),
        snap("r2_choice_rotation", "A choice: the current one ticked"), snap("r3_choice_rotation")) +
    row(col(280, head("A RESET ASKS FIRST"), snap("r2_confirm_reset")),
        col(456, head("&nbsp;"), snap("r3_confirm_reset", "Landscape: Cancel on the left")),
        col(456, head("&nbsp;"), note("Every reset asks on a screen of its own: the question, the action in red, "
                                      "and Cancel. The dope card's clears ask the same way (board 5).", 0),
                             note("<b>Sizes, the same on every screen:</b> an action (Pull, Done, Install, Start, "
                                  "Cancel, and the red button that confirms) is 122 px high, full width in "
                                  "portrait. A row that starts something that cannot be undone (Reset, Clear "
                                  "all, Forget network) is smaller: a 96 px row like the others, in red, last "
                                  "in its list. Three looks in all: orange for the main action, grey for the "
                                  "rest, red for what cannot be undone."))) +
    row(col(600, head("THE LIST"),
            table(["Page", "Its line says"], [
                ["Update available", "Only when a newer firmware was found (board 8)"],
                ["Timer", "5 s step, first shot on"],
                ["Dope", "12 targets, A, B, C"],
                ["Kestrel", "Off, or this unit's HUD name, or the Kestrel picked"],
                ["Level", "The background and the threshold"],
                ["Compass", "Not calibrated, or Calibrated, 52 uT (boards 10 to 14)"],
                ["Display", "Rotation 180°, brightness 100%"],
                ["Wi-Fi", "Its state: connected, not provisioned…"],
                ["Power", "Idle 5 min, sleep 5 h"],
                ["Advanced", "Log, sensor, charging"],
                ["About", "The firmware's version"],
            ], width=600, widths=[160, None])),
        col(628, head("HOW A ROW BEHAVES"),
            table(["Row", "A tap"], [
                ["A page", "Opens it; the back target (top left) returns"],
                ["A switch", "Turns it on or off, at once"],
                ["A choice", "Opens the full list, the current one ticked in orange; a tap picks and returns"],
                ["A number", "Opens the editor: minus, plus (hold to repeat), Done"],
                ["An action", "Does it, or asks first on a full screen"],
                ["Reset (red)", "Asks first; Reset or Cancel"],
                ["Grey text", "Nothing: information"],
            ], width=628, widths=[130, None]),
            note("Status at the top of every page: Wi-Fi and the battery. A row that does nothing in the unit's "
                 "present state is not shown (Forget network before there is one, the gains with another "
                 "background).")))
)

B8 = dict(file="08_settings_pages", title="The other settings pages", inner=title(
    "The other settings pages",
    "Display, Wi-Fi, Kestrel, Power, Advanced and About, and the update. Timer, Dope and Level are on their own "
    "boards; Compass on boards 10 to 14.") +
    row(snap("r2_page_Display_00", "Display"), snap("r2_page_WiFi_00", "Wi-Fi"),
        snap("r2_page_Kestrel_00", "Kestrel"), snap("r2_page_Power_00", "Power")) +
    row(col(1264, table(["Page", "Row", "Choices, or what it does", "Default"], [
        ["Display", "Screen rotation", "0°, 90°, 180°, 270°", "180°"],
        ["", "Screen brightness", "50 to 100%", "100%"],
        ["Wi-Fi", "Wi-Fi", "On or off", "On"],
        ["", "Set-up QR code", "While the unit has no network: a code for the set-up app", ""],
        ["", "Status, network name, address", "Its name on the network: owmc-&lt;number&gt;.local", ""],
        ["", "Forget network (red)", "Asks; the unit waits to be set up again", ""],
        ["Kestrel", "Kestrel", "Off, HUD (Device mode), Phone mode", "Off"],
        ["", "How to pair (HUD)", "The steps on the Kestrel (board 4)", ""],
        ["", "Find Kestrels nearby (Phone)", "Searches 8 s, lists up to 6; tap yours", ""],
        ["", "Reset Kestrel", "Turns it off and forgets the Kestrel picked", ""],
        ["Power", "Battery, USB, system, board", "Information", ""],
        ["", "Idle timeout", "Never, 1, 5, 10 min", "5 min"],
        ["", "Sleep timeout", "Never, 1, 2, 5 h", "5 h"],
        ["About", "Version, build, slots", "Information: the firmware running and the one beside it", ""],
    ], widths=[100, 260, None, 90]))) +
    row(snap("r2_page_Advanced_00", "Advanced"), snap("r2_page_Advanced_03"), snap("r2_page_Advanced_06"),
        snap("r2_page_Advanced_09")) +
    row(col(600, head("ADVANCED: FOR SETTING UP, NOT FOR A MATCH"),
            table(["Row", "Default"], [
                ["Log level", "Info"],
                ["USB remote control / Wi-Fi remote control", "On / Off. Wi-Fi remote control lets anyone on "
                                                             "the network control the unit: leave it off"],
                ["Recoil trigger level", "10 m/s²: how hard a shot must be to count"],
                ["Game rotation, Linear accel, Rotation vector", "On: the sensor's reports. Off stops what "
                                                                "uses them (the level, the recoil)"],
                ["Sensor calibration", "The factory's routine: done once, at the factory"],
                ["USB current limit, Charge current, Charge voltage", "1000 mA, 500 mA, 4.2 V"],
            ], width=600, widths=[300, None])),
        snap("r2_ota_offer", "An update offered"), snap("r2_ota_installed", "Installed: restart to run it")) +
    row(snap("r2_hub_update", "Found: a row at the top of Settings"),
        snap("r2_ota_offer_normal", "An ordinary update, offered from the row"),
        snap("r2_ota_progress", "Installing"), snap("r2_ota_failed", "Failed: the unit keeps its firmware")) +
    row(col(1264, head("UPDATES"),
            note("After Wi-Fi connects at start, the unit looks for a newer firmware once. If there is one, "
                 "<b>Update available</b> appears at the top of Settings; an important one is offered at once. "
                 "Install downloads it (Connecting, Preparing, Downloading, Checking), then Restart runs it. A "
                 "failed update leaves the unit on its firmware.", 0)))
)

B9 = dict(file="09_set_up_once", title="Set up once: Wi-Fi, the Kestrel, the factory", inner=title(
    "Set up once: Wi-Fi, the Kestrel, the factory",
    "What a new unit needs once: its Wi-Fi network, its Kestrel, and, at the factory, the sensor's calibration.") +
    row(col(280, head("WI-FI, NOT SET UP"), snap("r2_wifi_setup")),
        col(280, head("SET-UP QR CODE"), snap("r2_wifi_qr", "Drawn: the unit shows the real code")),
        col(632, head("A NETWORK FOR THE UNIT"),
            note("A new unit has no network. <b>Settings › Wi-Fi › Set-up QR code</b> shows a code for the set-up "
                 "app on a phone, which gives the unit the network's name and password.", 0),
            note("After the set-up time the page says “Set-up time is over. Switch Wi-Fi on to set it up again.” "
                 "Once it has a network: “The unit has its Wi-Fi network. Forget network to set it up again.”"),
            table(["Status", "Means"], [
                ["provisioning", "Waiting for the set-up app"],
                ["connecting, connected", "Joining its network, joined"],
                ["disconnected", "Lost its network; the unit keeps trying for a while"],
                ["provision expired, connect expired", "The time ran out: the radio is off"],
            ], width=632, widths=[250, None]))) +
    row(col(280, head("HUD MODE: HOW TO PAIR"), snap("r2_how_to_pair")),
        col(280, head("PHONE MODE"), snap("r2_kestrel_phone")),
        col(280, head("KESTRELS NEARBY"), snap("r2_kestrel_nearby", "Drawn: the Kestrels' own names")),
        col(280, head("ABOUT"), snap("r2_about"))) +
    row(col(600, head("THE KESTREL, TWO WAYS"),
            note("<b>HUD (Device mode):</b> the Kestrel connects to the unit. Pair once, on the Kestrel, with this "
                 "unit's HUD name (board 4). Needed for Stream.", 0),
            note("<b>Phone mode:</b> the unit connects to the Kestrel, as its phone app does. <b>Find Kestrels "
                 "nearby</b> searches about 8 s and lists what it hears with its signal; tap yours, and it is "
                 "<b>Picked</b>. The Kestrel in its normal Bluetooth mode, the phone app closed.")),
        col(628, head("ABOUT"),
            note("The firmware running, when it was built, and the slot beside it (the firmware an update would "
                 "replace). Information only.", 0))) +
    row(col(280, head("AT THE FACTORY"), snap("r2_cal_intro")), col(280, head("&nbsp;"), snap("r2_cal_place")),
        col(280, head("&nbsp;"), snap("r2_cal_turn")), col(280, head("&nbsp;"), snap("r2_cal_pass"))) +
    row(col(1264, head("SENSOR CALIBRATION (SETTINGS › ADVANCED)"),
            note("Once per unit, at the factory, on a flat, firm surface: it finds how the sensor sits in the case. "
                 "Stand the unit on its bottom edge (the orange bar), hands off until it beeps; turn it around on "
                 "the same edge until the ring shows 0°; turn it back. The ring is grey while it turns and orange "
                 "while it holds still. <b>Pass</b> shows the offset, the surface's own tilt and the repeat; "
                 "<b>Save</b> keeps it and clears the rifle zero. A repeat too large asks for it again.", 0)))
)

BOARDS = [B1, B2, B3, B4, B5, B6, B7, B8, B9]
