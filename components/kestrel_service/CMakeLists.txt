idf_component_register(
    SRCS "kestrel_service.c"
    INCLUDE_DIRS "include"
    REQUIRES bt kestrel_link esp_timer esp_hw_support heap log)

# The device defines kestrel_port.h's functions in its own main/, which the linker reads before this library: it is
# told to look for them from the start
foreach(fn battery_percent activity radio_blocked number load save checkpoint bt_up bt_down)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-u kestrel_port_${fn}")
endforeach()
