# The remote control's core, the same on every device (ADR-004, ADR-035): the reader of command lines on the USB
# console, the step that runs a command's screen work in the LVGL task (ADR-024), and the virtual pointer behind `tap`
# and `swipe`. Each device keeps its own commands. lvgl and esp_lvgl_port are managed components: each device's main
# lists them in its idf_component.yml
idf_component_register(
    SRCS "rc_serial.c" "rc_lvgl.c" "rc_pointer.c"
    INCLUDE_DIRS "include"
    REQUIRES lvgl esp_lvgl_port esp_driver_usb_serial_jtag freertos
    PRIV_REQUIRES heap log)
