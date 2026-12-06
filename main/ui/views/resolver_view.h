#ifndef RESOLVER_VIEW_H_
#define RESOLVER_VIEW_H_

#include <stdbool.h>

#include <lvgl.h>

// The ballistic resolver's tiles (ADR-023), only in a build with the resolver: left of the level, the stage card, a
// stage's targets with their holds worked out on the unit; below it, the set-up: the rifle and the weather. All calls
// with the LVGL lock held.

void create_resolver_view(lv_obj_t * parent);
void enable_resolver_view(bool enable);
void resolver_view_rotation_event_callback(lv_event_t * e);

void create_resolver_setup_view(lv_obj_t * parent);
void enable_resolver_setup_view(bool enable);
void resolver_setup_view_rotation_event_callback(lv_event_t * e);

#endif  // RESOLVER_VIEW_H_
