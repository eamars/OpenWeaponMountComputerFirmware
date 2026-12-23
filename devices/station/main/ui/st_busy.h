/* Whether the station is at work, or waits for what is done away from its screen: on a phone, on the rifle. Then it
 * counts as in use, untouched as it is, and neither goes dark nor switches itself off. */
#pragma once

/* What with, in a word; NULL when nothing. A wait with no news for five minutes, as long as the Kestrel's service waits
 * for a phone, has been left. In the LVGL task */
const char *st_busy(void);
