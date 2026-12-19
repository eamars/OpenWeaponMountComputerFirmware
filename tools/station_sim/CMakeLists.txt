# station_sim: the station's match screens (station/components/match) rendered on a PC to PNG files, from match files.
# Builds LVGL from the copy ESP-IDF's component manager put in managed_components (the station's version) and cJSON
# from ESP-IDF. See station_sim.py, which builds and runs it.
cmake_minimum_required(VERSION 3.20)
project(station_sim C)

set(REPO ${CMAKE_CURRENT_LIST_DIR}/../..)
set(LVGL_DIR ${REPO}/managed_components/lvgl__lvgl CACHE PATH "LVGL's sources")
# cJSON: the registry's espressif/cjson, as the station's build gets it (ESP-IDF 6 no longer carries it)
set(CJSON_DIR ${REPO}/station/managed_components/espressif__cjson/cJSON CACHE PATH "cJSON's sources")
if(NOT EXISTS ${CJSON_DIR}/cJSON.c)
    message(FATAL_ERROR "No cJSON at ${CJSON_DIR}: pass -DCJSON_DIR=<a folder with cJSON.c> (espressif/cjson)")
endif()

if(MSVC)
    add_compile_options(/utf-8 /W3 /wd4244 /wd4267 /wd4996 /D_CRT_SECURE_NO_WARNINGS)
endif()

file(GLOB_RECURSE LVGL_SRCS ${LVGL_DIR}/src/*.c)
add_library(lvgl STATIC ${LVGL_SRCS})
target_include_directories(lvgl PUBLIC ${LVGL_DIR} ${LVGL_DIR}/include/lvgl ${LVGL_DIR}/src ${CMAKE_CURRENT_LIST_DIR})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)

add_library(cjson STATIC ${CJSON_DIR}/cJSON.c)
target_include_directories(cjson PUBLIC ${CJSON_DIR})

add_subdirectory(${REPO}/station/components/match ${CMAKE_BINARY_DIR}/match)

file(GLOB FONT_SRCS ${CMAKE_CURRENT_LIST_DIR}/fonts/*.c)
add_executable(station_sim main.c ${FONT_SRCS})
target_link_libraries(station_sim PRIVATE match lvgl cjson)
