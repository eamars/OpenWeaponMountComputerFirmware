/* The loader's web interface, on the network the Tab5 is on: for an agent (its guide, web_guide.md, is served at /) and
 * for a person in a browser (web_page.html, at the same place). Anyone on the network may use it, while the list of
 * applications is up */
#pragma once

#define WEB_PORT 80

/* Served from now on; again: nothing */
void web_start(void);
