# The match file (ADR-035, format 2): read into the model the station's screens are made from (match_model), and
# match_view, a stage's picture of where things stand drawn from the agent's elements: the stage page shows it for a
# stage with no dope, and the proposals that place it (35.14) are to use it. No ESP-IDF API is used, so it builds for
# the Tab5 and on a PC (tools/sim) alike.
set(srcs match_model.c match_view.c match_view_picture.c)
if(ESP_PLATFORM)
    idf_component_register(SRCS ${srcs} INCLUDE_DIRS include REQUIRES cjson lvgl)
else()
    add_library(match STATIC ${srcs})
    target_include_directories(match PUBLIC include)
    target_link_libraries(match PUBLIC lvgl cjson)
endif()
