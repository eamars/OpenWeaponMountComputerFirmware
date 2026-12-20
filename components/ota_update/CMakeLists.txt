# The update (ADR-015, ADR-026, ADR-029), the same on every device (ADR-035): the engine that finds and installs a
# newer firmware, and the check a firmware installed over the air passes before it is kept. Each device fills in
# ota_port.h and keeps its own screens. json_parser is a managed component: each device's main lists it
idf_component_register(
    SRCS "ota_update.c" "firmware_check.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_https_ota esp_http_client esp_partition app_update esp_app_format wifi_service common
    PRIV_REQUIRES json_parser mbedtls esp_timer log)

# The device defines ota_port.h's functions in its own main/, which the linker reads before this library: it is told
# to look for them from the start
foreach(fn manifest_name offer show result hold_awake checkpoint)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-u ota_port_${fn}")
endforeach()
