# The Bluetooth stack's one owner (ADR-035): the Kestrel service and the OWMC link use one NimBLE host at a time
idf_component_register(
    SRCS "bt_host.c"
    INCLUDE_DIRS "include"
    REQUIRES bt log)

# As kestrel_service's port: the device defines bt_host_port.h's functions in its own main/
foreach(fn up down)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-u bt_host_port_${fn}")
endforeach()
