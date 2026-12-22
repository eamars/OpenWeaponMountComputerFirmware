# Its pages in the station's look: the station's own theme, parts, fonts and start screen, from the station's main
set(station "${CMAKE_CURRENT_LIST_DIR}/../../main")
file(GLOB fonts "${station}/fonts/*.c")
set(art "${station}/skins")
idf_component_register(SRCS "loader_main.c" "app_image.c" "loader_ui.c" "loader_remote.c" "finger.c" "look.c"
                            "${station}/ui/core/st_theme.c" "${station}/ui/core/st_kit.c"
                            "${station}/ui/core/st_icons.c" "${station}/ui/core/st_start.c"
                            "${station}/ui/core/st_list.c" "${station}/services/st_sd_esp.c"
                            "${art}/st_skin_art.c" "${art}/st_start_art_esp.c" ${fonts}
                       INCLUDE_DIRS "." "${station}/ui/core" "${station}/skins" "${station}/services"
                       EMBED_FILES "${art}/standard_start.jpg" "${art}/claude_start.jpg" "${art}/claude_page.jpg"
                                   "${art}/deepseek_start.jpg" "${art}/deepseek_page.jpg"
                       REQUIRES st_boot m5stack_tab5 lvgl esp_lvgl_port esp_timer spi_flash esp_rom fatfs
                                esp_driver_usb_serial_jtag bootloader_support esp_app_format rc_core rc_snap
                                esp_lcd esp_lcd_touch esp_lcd_touch_st7123 mbedtls esp_driver_jpeg nvs_flash
                                esp_partition)
target_compile_definitions(${COMPONENT_LIB} PRIVATE ST_FEW_FONTS)      # st_theme.c: 24, 32, 36 and 40
