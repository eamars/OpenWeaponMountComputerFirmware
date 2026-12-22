# Sources by role (AGENTS.md): app wiring, board bring-up, shared helpers, services (no UI), the UI (its core,
# the tiles, the settings pages), test and diagnostic tools, generated fonts, the skins' pictures
file(GLOB_RECURSE SRC_FILES "*.c" "*.cpp")  # a new file needs `idf.py reconfigure`
set(MAIN_INCLUDE_DIRS app board common services ui/core ui/views ui/settings tools fonts skins)

set(ALL_DEPS
    # Base requirements
    freertos
    lvgl
    esp_driver_gpio
    esp_driver_i2c
    esp_driver_ledc
    esp_driver_spi
    esp_lcd
    nvs_flash
    esp_lcd_touch
    esp_lvgl_port
    app_update
    esp_timer
    espcoredump
    esp_driver_usb_serial_jtag
    rc_snap
    rc_core

    # Sensor
    bno08x


    # 1.64" AMOLED display
    esp_lcd_sh8601
    esp_lcd_touch_ft3168

    # Wifi part
    esp_wifi
    network_provisioning
    esp_event
    esp_http_server
    esp_http_client

    # json parser
    json_parser

    # OTA
    esp_https_ota
    mbedtls

    # MDNS
    mdns

    # Power management
    XPowersLib
    esp_pm

    # The log kept across a restart, written through the cache (ADR-024)
    esp_mm

    # Kestrel pull over BLE (ADR-007), the service shared with the planning station (ADR-035)
    bt
    kestrel_link
    kestrel_service
    bt_host
    common

    # The link with the planning station (ADR-035)
    link_service
    owmc_link

    # Wi-Fi, shared with the planning station (ADR-035)
    wifi_service

    # The update and the firmware's check after it, shared with the planning station (ADR-035)
    ota_update

    # The ballistic resolver's interface (ADR-023), and its computing part where it is present
    resolver
)
if(DEFINED ENV{OWMC_RESOLVER_DIR})
    list(APPEND ALL_DEPS resolver_impl)
endif()



# The skins' pictures on the levelled screen (ADR-026), from tools/skins/make_level_pictures.py
set(SKIN_PICTURES skins/claude_level_portrait.bin skins/claude_level_landscape.bin
                  skins/deepseek_level_portrait.bin skins/deepseek_level_landscape.bin)
# Their button trims (ADR-026), from tools/skins/make_button_trims.py
list(APPEND SKIN_PICTURES skins/claude_action.bin skins/claude_confirm.bin skins/claude_pressed.bin
                          skins/deepseek_action.bin skins/deepseek_confirm.bin skins/deepseek_neutral.bin
                          skins/deepseek_pressed.bin)

idf_component_register(
    SRCS ${SRC_FILES}
    INCLUDE_DIRS ${MAIN_INCLUDE_DIRS}
    REQUIRES ${ALL_DEPS}
    EMBED_FILES ${SKIN_PICTURES})
