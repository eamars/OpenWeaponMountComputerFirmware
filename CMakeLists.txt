# The following lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# The ballistic resolver's switch (ADR-023), shared with the station's project (ADR-035)
include(${CMAKE_CURRENT_LIST_DIR}/cmake/resolver.cmake)
# "Trim" the build. Include the minimal set of components, main, and anything it depends on.
idf_build_set_property(MINIMAL_BUILD ON)
project(OpenWeaponMountComputerFirmware)
