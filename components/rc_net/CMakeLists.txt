# The remote control over Wi-Fi (ADR-013), shared by the unit and the shot timer (ADR-036): the device's commands,
# replies, snap lines and log on one TCP port, announced on mDNS through the Wi-Fi service. Each device gives its own
# commands (rc_net_config_t), as it does to the serial reader (components/rc_core)
idf_component_register(
    SRCS "rc_net.c"
    INCLUDE_DIRS "include"
    REQUIRES rc_core esp_event
    PRIV_REQUIRES wifi_service esp_wifi esp_netif lwip esp_app_format esp_mm log freertos esp_hw_support)
