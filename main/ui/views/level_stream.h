#ifndef LEVEL_STREAM_H_
#define LEVEL_STREAM_H_

#include <lvgl.h>

// The level's "Stream" foreground (ADR-020): the Kestrel's one target, mirrored. While it is shown the Kestrel service
// keeps its HUD link and reads the Kestrel's solution about once a second (kestrel_service.h); this shows the range,
// the elevation, the wind and the gust, large, under the tilt box.
// A hold is white while readings arrive. When they stop it stays, grey, with its age, and goes after 30 s; with no
// hold to show, the screen says what the stream is waiting for. Nothing here writes the dope card.
// All calls with the LVGL lock held.

void level_stream_create(lv_obj_t * overlay);
void level_stream_delete(void);
void level_stream_set_rotation(lv_display_rotation_t rotation);

#endif  // LEVEL_STREAM_H_
