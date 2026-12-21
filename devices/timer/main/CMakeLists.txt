file(GLOB_RECURSE SRC_FILES "*.c")  # a new file needs `idf.py reconfigure`
idf_component_register(SRCS ${SRC_FILES}
                       INCLUDE_DIRS app board her services ui tools
                       REQUIRES lvgl plex_fonts esp_lvgl_port esp_lcd_sh8601 esp_codec_dev esp_driver_i2c esp_driver_i2s
                                esp_driver_gpio esp_driver_spi esp_lcd esp_driver_usb_serial_jtag espcoredump
                                esp_psram esp_timer esp_app_format nvs_flash vfs rc_snap rc_core rc_net
                                wifi_service common esp_wifi esp_netif esp_partition)

# Her face (ADR-036, 36.10), baked by tools/her_face/bake_her.py: `idf.py flash` writes it to the `her` partition when
# it is there; a timer keeps the pack it has when it is not
set(HER_GIRL "claude" CACHE STRING "The girl whose face idf.py flash writes: claude or deepseek")
set(HER_PACK "${CMAKE_SOURCE_DIR}/../../tools/her_face/packs/${HER_GIRL}.bin")
if(EXISTS "${HER_PACK}")
    esptool_py_flash_to_partition(flash "her" "${HER_PACK}")
else()
    message(STATUS "No pack of hers at ${HER_PACK} (tools/her_face/bake_her.py ${HER_GIRL}): flash leaves hers as it is")
endif()
