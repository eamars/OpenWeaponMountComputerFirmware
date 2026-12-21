/*
 * The StopWatch's screen as LVGL draws it (ADR-036), the same on the StopWatch and on a PC (tools/sim/timer).
 *
 * The frame is 468 wide, from the CO5300's 6th column: the panel takes a window only from an even column, and the
 * round starts on the 7th. It is 466 tall, the panel's rows: no window may pass its last row. The round, 466 across,
 * starts at the frame's column 1 and row 0.
 */
#pragma once

#define TM_SCREEN_W     468
#define TM_SCREEN_H     466

#define TM_ROUND_D      466
#define TM_ROUND_R      233
#define TM_ROUND_X      1
#define TM_ROUND_Y      0
