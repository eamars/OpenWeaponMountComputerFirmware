# Sources by role (ADR-012, as the unit's): app wiring, board bring-up, services (no UI), the UI (its core and its
# views), generated fonts. ui/ and the services but *_esp.c draw and read only through LVGL, cJSON and st_platform.h,
# so they build on a PC too (tools/sim).
file(GLOB_RECURSE SRC_FILES "*.c")  # a new file needs `idf.py reconfigure`
idf_component_register(SRCS ${SRC_FILES}
                       INCLUDE_DIRS app services ui ui/core ui/views fonts skins
                       REQUIRES lvgl match cjson resolver m5stack_tab5 nvs_flash)
