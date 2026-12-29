# The networks a device knows, as they are stored: the Wi-Fi service's list (components/wifi_service), read too by the
# Tab5's loader (devices/station/loader), which joins the station's networks and has no room for the service
idf_component_register(SRCS "wifi_known.c" INCLUDE_DIRS "include" REQUIRES nvs_flash)
