# The station's radio (devices/station/radio), built with the station and carried in its image: at start the station
# puts it on the C6 when the C6 runs another (main/services/st_c6_esp.c), so a station flashed over USB or updated
# over the air brings its C6 with it. The radio's build and its settings stay in the station's build folder.
set(radio_id "${CMAKE_CURRENT_BINARY_DIR}/radio_id.c")
idf_component_register(SRCS "radio_image.c" "${radio_id}" INCLUDE_DIRS "include")

set(radio_dir "${CMAKE_CURRENT_LIST_DIR}/../../radio")
set(radio_build "${BUILD_DIR}/radio")
set(radio_bin "${radio_build}/owmc_station_radio.bin")
idf_build_get_property(python PYTHON)
idf_build_get_property(idf_path IDF_PATH)

# ESP-IDF's own build, for the C6, as a step of the station's: ninja runs it each build and it does only what changed
externalproject_add(station_radio
    SOURCE_DIR "${radio_dir}"
    BINARY_DIR "${radio_build}"
    CONFIGURE_COMMAND ""
    BUILD_COMMAND ${python} "${idf_path}/tools/idf.py" -C "${radio_dir}" -B "${radio_build}"
                  -D "SDKCONFIG=${radio_build}/sdkconfig" build
    INSTALL_COMMAND ""
    BUILD_ALWAYS 1
    BUILD_BYPRODUCTS "${radio_bin}"
    USES_TERMINAL_BUILD TRUE)

target_add_binary_data(${COMPONENT_LIB} "${radio_bin}" BINARY DEPENDS station_radio)
add_custom_command(OUTPUT "${radio_id}"
    COMMAND ${python} "${CMAKE_CURRENT_LIST_DIR}/radio_id.py" "${radio_bin}" "${radio_id}"
    DEPENDS "${radio_bin}" station_radio "${CMAKE_CURRENT_LIST_DIR}/radio_id.py" VERBATIM)
