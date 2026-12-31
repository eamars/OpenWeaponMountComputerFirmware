# M5Stack's GNSS module: its motion sensor and compass over Bosch's own drivers (ADR-038), its satellite receiver and its
# barometer (ADR-039): see README.md. No ESP-IDF API is used, so it builds for the Tab5 and on a PC (tools/compass) alike.
set(bosch bmi270_sensorapi/bmi270.c bmi270_sensorapi/bmi2.c bmm150_sensorapi/bmm150.c)
set(dirs bmi270_sensorapi bmm150_sensorapi)     # not for others: Espressif's BMI270 driver has a bmi270.h too
if(ESP_PLATFORM)
    idf_component_register(SRCS gnss_module.c gnss_receiver.c gnss_barometer.c ${bosch} INCLUDE_DIRS include PRIV_INCLUDE_DIRS ${dirs})
    set(lib ${COMPONENT_LIB})
else()
    set(lib gnss_module)
    add_library(gnss_module STATIC gnss_module.c gnss_receiver.c gnss_barometer.c ${bosch})
    target_include_directories(gnss_module PUBLIC include PRIVATE ${dirs})
endif()
# The field in fractions of a uT; and its copy of the 8 KB the chip is given under a name of its own, as Espressif's
# driver has the same one
target_compile_definitions(${lib} PRIVATE BMM150_USE_FLOATING_POINT bmi270_config_file=gnss_bmi270_config_file)
