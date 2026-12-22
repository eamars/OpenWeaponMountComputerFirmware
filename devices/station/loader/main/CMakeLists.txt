# The words in the station's font (devices/station/main/fonts)
set(fonts "${CMAKE_CURRENT_LIST_DIR}/../../main/fonts")
idf_component_register(SRCS "loader_main.c" "app_image.c" "loader_ui.c" "loader_remote.c" "finger.c"
                            "${fonts}/plex_24.c" "${fonts}/plex_32.c"
                       INCLUDE_DIRS "."
                       REQUIRES st_boot m5stack_tab5 lvgl esp_lvgl_port esp_timer spi_flash esp_rom fatfs
                                esp_driver_usb_serial_jtag bootloader_support esp_app_format rc_core rc_snap
                                esp_lcd esp_lcd_touch esp_lcd_touch_st7123 mbedtls)
