# The settings' storage in NVS (a struct a namespace, with a CRC) and a device's number, for every device
idf_component_register(
    SRCS "common.c"
    INCLUDE_DIRS "include"
    REQUIRES nvs_flash esp_hw_support esp_rom heap log)
