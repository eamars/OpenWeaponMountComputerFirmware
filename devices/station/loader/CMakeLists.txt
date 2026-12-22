# The Tab5's loader (ADR-035, step 9): a small program at the flash's end that lists the apps on the card, copies one
# to the flash and starts it. Never overwritten by an app, so a copy cut short is done again
cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components/st_boot" "${CMAKE_CURRENT_LIST_DIR}/../../../components")
idf_build_set_property(MINIMAL_BUILD ON)
if(CMAKE_HOST_WIN32)
    set(CMAKE_NINJA_FORCE_RESPONSE_FILE ON)     # a compile's command line has a limit on Windows (cmake/device.cmake)
endif()
project(owmc_loader)
