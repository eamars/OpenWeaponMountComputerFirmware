# Sources by role (ADR-012, as the unit's): app wiring, board bring-up, services (no UI), the UI (its core and its
# views); its fonts are components/plex_fonts, shared with the timer. ui/ and the services but *_esp.c draw and read
# only through LVGL, cJSON and st_platform.h, so they build on a PC too (tools/sim).
file(GLOB_RECURSE SRC_FILES "*.c")  # a new file needs `idf.py reconfigure`
set(DEPS lvgl plex_fonts match cjson m5stack_tab5 nvs_flash esp_lvgl_port esp_hosted esp_driver_usb_serial_jtag
         espcoredump esp_psram esp_timer esp_app_format rc_snap rc_core kestrel_service kestrel_link bt bmi270 esp_codec_dev
         esp_io_expander esp_driver_i2c fatfs esp_driver_ppa esp_lcd
         # Wi-Fi and the update, as the unit's (ADR-035); the C6's radio, carried to put on it
         wifi_service ota_update radio_image
         # the ballistic resolver's interface (ADR-023), and its computing part where it is present, as the unit's
         resolver)
if(DEFINED ENV{OWMC_RESOLVER_DIR})
    list(APPEND DEPS resolver_impl)
endif()
idf_component_register(SRCS ${SRC_FILES}
                       INCLUDE_DIRS app board services ui ui/core ui/views skins tools
                       REQUIRES ${DEPS})
