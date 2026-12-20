# The station's radio (ADR-035): ESP-Hosted's co-processor firmware for the Tab5's ESP32-C6, with Wi-Fi and Bluetooth's
# controller, version-matched to the station's ESP-Hosted. The station's build builds it (components/radio_image) and
# carries its image; at start the station puts it on the C6 when the C6 runs another (main/services/st_c6_esp.c).
cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(owmc_station_radio)
