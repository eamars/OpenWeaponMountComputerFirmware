# The station's compass on a PC (ADR-038): the station's own sources and Bosch's drivers over a pretend module. See
# compass_check.py
cmake_minimum_required(VERSION 3.20)
project(compass_check C)
set(STATION ${CMAKE_CURRENT_LIST_DIR}/../../devices/station)
if(MSVC)
    add_compile_options(/utf-8 /wd4996 /D_CRT_SECURE_NO_WARNINGS)
endif()
add_subdirectory(${STATION}/components/gnss_module ${CMAKE_BINARY_DIR}/gnss_module)
add_executable(compass_check compass_check.c receiver_check.c pretend_module.c ${STATION}/main/services/st_compass.c
               ${STATION}/main/services/st_motion.c ${STATION}/main/services/st_wind.c)
target_include_directories(compass_check PRIVATE ${STATION}/main/services)
target_link_libraries(compass_check PRIVATE gnss_module)
if(MSVC)
    target_compile_options(compass_check PRIVATE /W4)
endif()
