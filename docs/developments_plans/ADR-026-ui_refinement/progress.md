# ADR-026 progress

## Opened (2026-12-08)

Approved by the owner as drafted. Step 1 first: Stream drawn in Match's band on boards 03 and 04, for the owner, before any code.

## Step 1: Stream drawn in Match's band (2026-12-08)

Boards 03 and 04 redrawn and published to the canvas for the owner, no code yet. The boards' scripts now draw Match and Stream with one band (`band()` in `screens.py`), as the firmware will.
- Live: the gun's name in orange where the target's name is, the range after it, then Match's two rows. "6.5cm-140-24  603 m" just fits the portrait's 248 px: a longer gun name needs cutting with an ellipsis in the firmware, the range kept whole.
- An old hold: its age where the name is and the state in one short word after it (waiting, connecting, no solution, not answering; new words in the Stream view, one per stream state), the numbers in the theme's dim grey.
- No hold: the state in the band's first line, on two lines in portrait ("Waiting for the Kestrel (HUD-n)" is 37 characters).
- The timer's bar is not drawn; its place is kept, so the numbers sit where Match's do.
