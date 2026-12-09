"""Board 00: the buttons, one look per meaning, with every state a look has."""
from layout import col, head, note, row, table, title
from screens import CHECK, CHEVRON, icon, toggle

TITLE = "Buttons: one look per meaning"
FILE = "00_buttons"

ORANGE = "#f57c00"          # the main action: LV_PALETTE_ORANGE darken 2
BLUE = "#0288d1"            # confirm a value: LV_PALETTE_LIGHT_BLUE darken 2
DANGER = "#c62828"          # asks first: cannot be undone, or can do harm. LV_PALETTE_RED darken 2
GREY = "#424242"            # every other button: LV_PALETTE_GREY darken 3
PRESSED = "#212121"         # any button while a finger is on it: LV_PALETTE_GREY darken 4
VALUE = "#ff9800"           # a row's value and icon, and work in progress


def sample(label, bg, colour="#fff", w=264, h=122, size=32, cross=False):
    """A button at its real size."""
    x = ('<svg width="100%" height="100%" viewBox="0 0 10 10" preserveAspectRatio="none" '
         'style="position:absolute;inset:0"><line x1="0" y1="0" x2="10" y2="10" stroke="#ff5252" stroke-width=".15">'
         '</line><line x1="10" y1="0" x2="0" y2="10" stroke="#ff5252" stroke-width=".15"></line></svg>') if cross else ""
    return (f'<div style="position:relative;width:{w}px;height:{h}px;background:{bg};border-radius:22px;display:flex;'
            f'align-items:center;justify-content:center;gap:12px;font-family:Montserrat,sans-serif;font-size:{size}px;'
            f'color:{colour};flex:none">{label}{x}</div>')


def setting(label, value, bg=GREY, right="", left=""):
    """A setting row at its real size (portrait, 264 x 96)."""
    return (f'<div style="width:264px;height:96px;background:{bg};border-radius:22px;display:flex;align-items:center;'
            f'padding:0 16px 0 {16 if left else 20}px;box-sizing:border-box;font-family:Montserrat,sans-serif;flex:none">'
            f'{left}<div style="flex:1;margin-left:{12 if left else 0}px"><div style="font-size:23px;line-height:26px;'
            f'color:#fff">{label}</div><div style="font-size:18px;line-height:21px;color:{VALUE}">{value}</div></div>'
            f'{right}</div>')


def state(name, item, caption=""):
    cap = f'<p class="note" style="margin-top:8px">{caption}</p>' if caption else ""
    return col(264, head(name), item, cap)


def empty(text):
    return col(264, head("&nbsp;"), f'<p class="note" style="margin-top:0">{text}</p>')


def look(name, meaning, *states):
    return row(col(300, f'<div style="font-size:20px;font-weight:600;color:#f0f0f0">{name}</div>',
                   f'<p class="note" style="margin-top:8px">{meaning}</p>'), *states, gap=36, top=40)


INNER = (title(TITLE, "The colour of a button says what a tap does, the same on every screen. Each look below is "
               "drawn at its real size with every state it has; nothing else is drawn on a button.") +

         look("Main action", "Orange: what the screen is for. <b>Pull, Install, Restart, Start, Save, Try again, "
                             "Reboot,</b> the Done that ends a routine.",
              state("NORMAL", sample("Pull", ORANGE)),
              state("PRESSED", sample("Pull", PRESSED), "Any button turns dark grey while a finger is on it; its words stay clear."),
              state("WORKING", sample("Pulling…", GREY, VALUE),
                    "While what it started is under way: grey, its words in orange. A tap does nothing then.")) +

         look("Confirm a value", "Blue: keeps the value just set and goes back. <b>Done</b> in the value editor, "
                                 "<b>Set</b> on the aim screen.",
              state("NORMAL", sample("Done", BLUE)),
              state("PRESSED", sample("Done", PRESSED)),
              empty("No other state.")) +

         look("Asks first", "Red: for what cannot be undone, or can do harm, and it always asks first. The row or "
                            "button that starts it is smaller (a 96 px row, last in its list); the button on the "
                            "question that does it is an action (122 px). A setting that can do harm stays a grey "
                            "row, marked ⚠: it asks before a change away from its default (board 3.6).",
              state("STARTS IT", sample("Clear all", DANGER, h=96, size=30),
                    "<b>Clear all, Reset…, Forget network, Power off</b> (the power menu is its own question)."),
              state("DOES IT", sample("Clear", DANGER), "On the question, beside Cancel, named for what it does: "
                                                        "Clear, Reset, Change, Turn on."),
              state("PRESSED", sample("Clear", PRESSED))) +

         look("Neutral", "Grey: everything else. <b>Cancel, Redo, minus and plus,</b> a cell that opens an editor.",
              state("NORMAL", sample("Cancel", GREY)),
              state("PRESSED", sample("Cancel", PRESSED)),
              state("SELECTED", sample(f'{CHECK}1:30', ORANGE),
                    "The one picked: an armed timer preset, the current choice in a list. The main action's orange, with a tick.")) +

         look("Setting row", "Grey, 96 px: a label in white, its value in orange, an orange icon on the hub.",
              state("NORMAL", setting("Card size", "12 targets")),
              state("PRESSED", setting("Card size", "12 targets", PRESSED)),
              state("SWITCH", setting("Next target<br>on a shot", "", right=toggle(True)),
                    "A switch: orange when on, grey when off. It changes at once.")) +

         look("Back", "Grey with an orange chevron, top left on every page.",
              state("NORMAL", sample(CHEVRON, GREY, w=92, h=92)),
              state("PRESSED", sample(CHEVRON, PRESSED, w=92, h=92)),
              empty("")) +

         row(col(614, head("SIZES"),
                 table(["", "Portrait", "Landscape"], [
                     ["An action (every look but the row)", "264 × 122, or 122 × 122 side by side", "122 high"],
                     ["A row, and what starts something that asks first", "264 × 96", "122 high"],
                     ["Between two buttons", "20 px", "20 px"],
                     ["From the screen's edge", "8 px", "8 px"],
                     ["Corners", "22 px", "22 px"],
                 ], width=614, widths=[250, None, None]),
                 note("The same job has the same size on every screen.")),
             col(614, head("NEVER ON A BUTTON"),
                 row(sample("Reset Timer", GREY, "#ef5350", h=96, size=26, cross=True),
                     sample("Install", GREY, "#757575", h=96, size=26, cross=True), gap=20, top=0),
                 note("<b>Red words on grey:</b> red means it asks first, which only the red button says; and red "
                      "text on grey hardly shows on the AMOLED. <b>A greyed-out button:</b> a button that cannot act "
                      "now is not shown, or shows the work under way. <b>Orange words on grey</b> only for work under "
                      "way (and a row's value). <b>No second shade</b> of a colour, and no colour beyond these."))))
