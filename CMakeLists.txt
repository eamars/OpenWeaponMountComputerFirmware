# The following lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# The ballistic resolver (ADR-023): built only where OWMC_RESOLVER_DIR names the component folder `resolver_impl`; CI
# and every other clone build the stand-in in components/resolver. A build with it says so in its version
if(DEFINED ENV{OWMC_RESOLVER_DIR})
    get_filename_component(OWMC_RESOLVER_NAME "$ENV{OWMC_RESOLVER_DIR}" NAME)
    if(NOT EXISTS "$ENV{OWMC_RESOLVER_DIR}/CMakeLists.txt" OR NOT OWMC_RESOLVER_NAME STREQUAL "resolver_impl")
        message(FATAL_ERROR "OWMC_RESOLVER_DIR must name a component folder called resolver_impl: "
                            "$ENV{OWMC_RESOLVER_DIR}")
    endif()
    list(APPEND EXTRA_COMPONENT_DIRS "$ENV{OWMC_RESOLVER_DIR}")
    git_describe(OWMC_GIT_VERSION "${CMAKE_CURRENT_LIST_DIR}")
    set(PROJECT_VER "${OWMC_GIT_VERSION}+resolver")
    message(STATUS "Building WITH the resolver, version ${PROJECT_VER}")
else()
    message(STATUS "Building without the resolver")
endif()
# "Trim" the build. Include the minimal set of components, main, and anything it depends on.
idf_build_set_property(MINIMAL_BUILD ON)
project(OpenWeaponMountComputerFirmware)
