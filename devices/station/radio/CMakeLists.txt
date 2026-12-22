# The station's radio (ADR-035): ESP-Hosted's co-processor firmware for the Tab5's ESP32-C6, with Wi-Fi and Bluetooth's
# controller, version-matched to the station's ESP-Hosted. The station's build builds it (components/radio_image) and
# carries its image; at start the station puts it on the C6 when the C6 runs another (main/services/st_c6_esp.c).
cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
if(CMAKE_HOST_WIN32)
    set(CMAKE_NINJA_FORCE_RESPONSE_FILE ON)     # a compile's options in a file: longer than Windows takes (device.cmake)
endif()
set(PROJECT_VER "station")      # not the repository's: a commit that leaves the radio alone leaves its image the same
project(owmc_station_radio)
