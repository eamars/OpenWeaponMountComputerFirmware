# The station's match screens: the match file read (match_model) and drawn (match_view). No ESP-IDF API is used, so
# the same sources build on a PC (tools/station_sim) to render the screens to pictures.
set(srcs match_model.c match_view.c match_view_picture.c)
if(ESP_PLATFORM)
    idf_component_register(SRCS ${srcs} INCLUDE_DIRS include REQUIRES json lvgl)
else()
    add_library(match STATIC ${srcs})
    target_include_directories(match PUBLIC include)
    target_link_libraries(match PUBLIC lvgl cjson)
endif()
