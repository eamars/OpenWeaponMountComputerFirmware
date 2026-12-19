#ifndef RESOLVER_VIEW_H_
#define RESOLVER_VIEW_H_

#include <stdbool.h>

#include <lvgl.h>

// The ballistic resolver's tiles (ADR-023, ADR-027), only in a build with the resolver, in a row left of the level:
// the target card (its targets with their holds worked out on the unit), the rifles kept, and the weather. All calls
// with the LVGL lock held.

void create_resolver_view(lv_obj_t * parent);
void enable_resolver_view(bool enable);
void resolver_view_rotation_event_callback(lv_event_t * e);

void create_resolver_rifles_view(lv_obj_t * parent);
void enable_resolver_rifles_view(bool enable);
void resolver_rifles_view_rotation_event_callback(lv_event_t * e);

void create_resolver_weather_view(lv_obj_t * parent);
void enable_resolver_weather_view(bool enable);
void resolver_weather_view_rotation_event_callback(lv_event_t * e);

#endif  // RESOLVER_VIEW_H_
