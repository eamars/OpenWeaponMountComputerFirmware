# What every device's ESP-IDF project in this repository shares (ADR-035). A device's CMakeLists.txt
# (devices/<device>/CMakeLists.txt) includes it after ESP-IDF's project.cmake and before project().
#
# - The shared components: components/ at the repository's root, the parts two devices or more use. A device's own
#   are in its own components/ folder, which ESP-IDF finds by itself. Only what a device's main requires is built.
# - The ballistic resolver's switch (ADR-023): built only where OWMC_RESOLVER_DIR names the component folder
#   `resolver_impl`; CI and every other clone build the stand-in in components/resolver. A build with it says so in
#   its version.
get_filename_component(OWMC_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
list(APPEND EXTRA_COMPONENT_DIRS "${OWMC_ROOT}/components")

if(DEFINED ENV{OWMC_RESOLVER_DIR})
    get_filename_component(OWMC_RESOLVER_NAME "$ENV{OWMC_RESOLVER_DIR}" NAME)
    if(NOT EXISTS "$ENV{OWMC_RESOLVER_DIR}/CMakeLists.txt" OR NOT OWMC_RESOLVER_NAME STREQUAL "resolver_impl")
        message(FATAL_ERROR "OWMC_RESOLVER_DIR must name a component folder called resolver_impl: "
                            "$ENV{OWMC_RESOLVER_DIR}")
    endif()
    list(APPEND EXTRA_COMPONENT_DIRS "$ENV{OWMC_RESOLVER_DIR}")
    git_describe(OWMC_GIT_VERSION "${CMAKE_SOURCE_DIR}")
    set(PROJECT_VER "${OWMC_GIT_VERSION}+resolver")
    message(STATUS "Building WITH the resolver, version ${PROJECT_VER}")
else()
    message(STATUS "Building without the resolver")
endif()

# "Trim" the build: main, and anything it depends on
idf_build_set_property(MINIMAL_BUILD ON)

# On Windows a compile's command line has a limit (32 767 characters), which the station's link stub passes with every
# component's include folders: Ninja hands each compile its options in a file instead
if(CMAKE_HOST_WIN32)
    set(CMAKE_NINJA_FORCE_RESPONSE_FILE ON)
endif()
