# The planning station (ADR-035): the M5Stack Tab5, its own ESP-IDF project beside the rifle's unit at the
# repository's root. It names each shared component it uses rather than the whole of ../components, which holds the
# unit's own drivers and a patched copy of an ESP-IDF component.
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

set(OWMC_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
list(APPEND EXTRA_COMPONENT_DIRS ${OWMC_ROOT}/components/resolver)
# The ballistic resolver's switch, the same for every device (ADR-023)
include(${OWMC_ROOT}/cmake/resolver.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(OWMCStation)
