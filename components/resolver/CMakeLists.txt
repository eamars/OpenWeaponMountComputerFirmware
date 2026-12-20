# The resolver's interface (ADR-023). Without OWMC_RESOLVER_DIR the stand-in implements it; with it, the component
# that folder holds (`resolver_impl`) does, and the device's main requires it (its main/CMakeLists.txt)
if(DEFINED ENV{OWMC_RESOLVER_DIR})
    set(RESOLVER_SRCS "")
else()
    set(RESOLVER_SRCS "resolver_none.c")
endif()

idf_component_register(
    SRCS ${RESOLVER_SRCS}
    INCLUDE_DIRS "include"
    REQUIRES esp_common)
