# The Wi-Fi service (ADR-005 step 3): joins the network set up through the phone's provisioning app, names the device
# on it (DHCP and mDNS) and switches the radio off when unused, for every device. Each fills in wifi_port.h
idf_component_register(
    SRCS "wifi.c" "wifi_networks.c" "wifi_provision.c"
    INCLUDE_DIRS "include"
    # mdns and network_provisioning are managed components: each device's main lists them in its idf_component.yml,
    # so a device's dependencies.lock alone says which version it builds
    REQUIRES esp_wifi esp_event esp_netif common network_provisioning nvs_flash wifi_known
    PRIV_REQUIRES mdns esp_timer esp_hw_support log)

# The device defines wifi_port.h's functions in its own main/, which the linker reads before this library: it is told
# to look for them from the start
foreach(fn setup_prefix host_prefix checkpoint)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-u wifi_port_${fn}")
endforeach()
