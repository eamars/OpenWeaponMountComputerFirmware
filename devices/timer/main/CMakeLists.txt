file(GLOB_RECURSE SRC_FILES "*.c")  # a new file needs `idf.py reconfigure`
idf_component_register(SRCS ${SRC_FILES}
                       INCLUDE_DIRS app board services ui tools
                       REQUIRES lvgl plex_fonts esp_lvgl_port esp_lcd_sh8601 esp_codec_dev esp_driver_i2c esp_driver_i2s
                                esp_driver_gpio esp_driver_spi esp_lcd esp_driver_usb_serial_jtag espcoredump
                                esp_psram esp_timer esp_app_format nvs_flash vfs rc_snap rc_core rc_net
                                wifi_service common esp_wifi esp_netif)
