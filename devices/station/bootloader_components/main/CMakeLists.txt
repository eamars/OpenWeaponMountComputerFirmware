# The station's bootloader (ADR-035, step 9): ESP-IDF's, with one choice more, the loader or the app. A component
# named main takes the place of ESP-IDF's own (its bootloader_override example)
idf_component_register(SRCS "bootloader_start.c"
                       INCLUDE_DIRS "../../components/st_boot/include"
                       REQUIRES bootloader bootloader_support esp_hal_pmu)

idf_build_get_property(scripts BOOTLOADER_LINKER_SCRIPT)
target_linker_script(${COMPONENT_LIB} INTERFACE "${scripts}")
