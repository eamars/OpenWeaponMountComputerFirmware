# Sources by role (ADR-012, as the unit's): app wiring, board bring-up, services (no UI), the UI (its core and its
# views); its fonts are components/plex_fonts, shared with the timer. ui/ and the services but *_esp.c draw and read
# only through LVGL, cJSON and st_platform.h, so they build on a PC too (tools/sim).
file(GLOB_RECURSE SRC_FILES "*.c")  # a new file needs `idf.py reconfigure`
set(DEPS lvgl plex_fonts match cjson m5stack_tab5 nvs_flash esp_lvgl_port esp_hosted esp_driver_usb_serial_jtag espcoredump
         esp_psram esp_timer esp_app_format rc_snap rc_core rc_net crash_report kestrel_service kestrel_link bt bt_host link_service owmc_link common bmi270 gnss_module xero esp_codec_dev
         esp_io_expander esp_driver_i2c esp_driver_jpeg esp_driver_ledc esp_driver_uart fatfs esp_driver_ppa esp_lcd esp_lcd_touch
         # Wi-Fi and the update, as the unit's (ADR-035); the C6's radio, carried to put on it
         wifi_service ota_update radio_image
         # the loader's place in the flash, and the way to it (step 9)
         st_boot bootloader_support spi_flash
         # the agent's interface over Wi-Fi (st_api_esp.c)
         esp_http_server
         # the ballistic resolver's interface (ADR-023), and its computing part where it is present, as the unit's
         resolver)
if(DEFINED ENV{OWMC_RESOLVER_DIR})
    list(APPEND DEPS resolver_impl)
endif()
# the guide, the match file's format and the interface's paths, as an agent reads them (st_api.c)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include(${CMAKE_CURRENT_LIST_DIR}/../cmake/st_texts.cmake)
    st_texts(${CMAKE_CURRENT_BINARY_DIR}/st_texts.c)
    list(APPEND SRC_FILES ${CMAKE_CURRENT_BINARY_DIR}/st_texts.c)
endif()
idf_component_register(SRCS ${SRC_FILES}
                       INCLUDE_DIRS app board services ui ui/core ui/views skins tools
                       EMBED_FILES skins/standard_start.jpg skins/claude_start.jpg skins/claude_page.jpg
                                   skins/deepseek_start.jpg skins/deepseek_page.jpg
                       REQUIRES ${DEPS})
