# The OWMC link over Bluetooth LE (ADR-035, link.md): the connections, the bonds and who is linked, for the rifle's unit
# and the planning station, later the shot timer. The messages are owmc_link's; the device fills in link_port.h
idf_component_register(
    SRCS "link_service.c"
    INCLUDE_DIRS "include"
    REQUIRES bt bt_host owmc_link common esp_timer heap log)

foreach(fn self blocked thing told question)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-u link_port_${fn}")
endforeach()
