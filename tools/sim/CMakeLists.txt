# tools/sim: a device's screens on a PC, the device's own UI sources built against the same LVGL, in an SDL window or
# drawn to PNG files. One host for every device of the repository; today the station (ADR-035). See sim.py.
#   The station: devices/station's main/ui and main/services (but *_esp.c, the Tab5's own), its fonts and the match
#   component; tools/sim/station holds the PC's stand-ins for what the Tab5 reads from its hardware.
cmake_minimum_required(VERSION 3.20)
project(owmc_sim C)

set(REPO ${CMAKE_CURRENT_LIST_DIR}/../..)
set(STATION ${REPO}/devices/station)
# LVGL and cJSON as the station's build fetched them (idf.py set-target in devices/station), so a PC draws what the Tab5 does
set(LVGL_DIR ${STATION}/managed_components/lvgl__lvgl CACHE PATH "LVGL's sources")
set(CJSON_DIR ${STATION}/managed_components/espressif__cjson/cJSON CACHE PATH "cJSON's sources")
set(SDL2_DIR "" CACHE PATH "SDL2's Visual Studio package (SDL2-devel-*-VC), unpacked")
foreach(need ${LVGL_DIR}/lvgl.h ${CJSON_DIR}/cJSON.c ${SDL2_DIR}/include/SDL.h)
    if(NOT EXISTS ${need})
        message(FATAL_ERROR "Missing ${need}: run idf.py set-target esp32p4 in devices/station once, and pass -DSDL2_DIR")
    endif()
endforeach()

if(MSVC)
    add_compile_options(/utf-8 /W3 /wd4244 /wd4267 /wd4996 /D_CRT_SECURE_NO_WARNINGS)
endif()

file(GLOB_RECURSE LVGL_SRCS ${LVGL_DIR}/src/*.c)
add_library(lvgl STATIC ${LVGL_SRCS})
target_include_directories(lvgl PUBLIC ${LVGL_DIR} ${LVGL_DIR}/include/lvgl ${LVGL_DIR}/src ${CMAKE_CURRENT_LIST_DIR}
                           ${SDL2_DIR}/include)
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE SDL_MAIN_HANDLED)
target_link_libraries(lvgl PUBLIC ${SDL2_DIR}/lib/x64/SDL2.lib)

add_library(cjson STATIC ${CJSON_DIR}/cJSON.c)
target_include_directories(cjson PUBLIC ${CJSON_DIR})

add_subdirectory(${STATION}/components/match ${CMAKE_BINARY_DIR}/match)

file(GLOB_RECURSE STATION_SRCS ${STATION}/main/ui/*.c ${STATION}/main/services/*.c ${STATION}/main/fonts/*.c
     ${STATION}/main/skins/*.c)
list(FILTER STATION_SRCS EXCLUDE REGEX "_esp\\.c$")
file(GLOB SIM_STATION_SRCS ${CMAKE_CURRENT_LIST_DIR}/station/*.c)
include(${STATION}/cmake/st_texts.cmake)
st_texts(${CMAKE_BINARY_DIR}/st_texts.c)
add_executable(station_sim ${STATION_SRCS} ${SIM_STATION_SRCS} ${CMAKE_BINARY_DIR}/st_texts.c
               ${STATION}/loader/main/loader_ui.c)      # the loader's pages too (loader_sim.c)
target_include_directories(station_sim PRIVATE ${STATION}/main/ui ${STATION}/main/ui/core ${STATION}/main/ui/views
                           ${STATION}/main/services ${STATION}/main/skins ${STATION}/loader/main)
target_compile_definitions(station_sim PRIVATE STATION_SKINS="${STATION}/main/skins")
target_link_libraries(station_sim PRIVATE match lvgl cjson)
add_custom_command(TARGET station_sim POST_BUILD
                   COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SDL2_DIR}/lib/x64/SDL2.dll $<TARGET_FILE_DIR:station_sim>)
