# The rifle's unit: the ESP32-S3 with the AMOLED touch screen, mounted on the rifle. One of this repository's devices,
# each its own ESP-IDF project under devices/ (ADR-035).
# The following lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# What every device's project shares: the shared components, the resolver's switch, the trimmed build
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/device.cmake)
project(OpenWeaponMountComputerFirmware)
