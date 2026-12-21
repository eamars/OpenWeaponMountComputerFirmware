# IBM Plex Sans Condensed Medium as LVGL fonts, the planning station's and the shot timer's (ADR-035, ADR-036); made by
# make_fonts.py. lvgl is a managed component: each device's main lists it in its idf_component.yml
idf_component_register(
    SRCS "plex_24.c" "plex_28.c" "plex_30.c" "plex_32.c" "plex_36.c" "plex_40.c" "plex_48.c" "plex_56.c" "plex_64.c" "plex_84.c"
         "plex_96.c" "plex_140.c"
    INCLUDE_DIRS "include"
    REQUIRES lvgl)
