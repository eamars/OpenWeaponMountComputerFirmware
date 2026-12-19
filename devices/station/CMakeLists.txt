# The planning station (ADR-035): the M5Stack Tab5. One of this repository's devices, each its own ESP-IDF project
# under devices/.
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# What every device's project shares: the shared components, the resolver's switch, the trimmed build
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/device.cmake)
project(OWMCStation)
