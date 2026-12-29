# The planning station (ADR-035): the M5Stack Tab5. One of this repository's devices, each its own ESP-IDF project
# under devices/.
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# What every device's project shares: the shared components, the resolver's switch, the trimmed build
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/device.cmake)

# NimBLE does not pair again by itself with a device that has forgotten the station (it has no setting for this): a Garmin
# Xero asked to pair unoffered restarts (ADR-040). It is an error instead, which the link and the Xero's service read
idf_build_set_property(COMPILE_OPTIONS "-DMYNEWT_VAL_BLE_RESTART_PAIR=0" APPEND)
project(OWMCStation)
