# The OWMC link's messages (ADR-035, link.md): how the rifle's unit, the station and the shot timer talk to each other.
# No Bluetooth, no task and no allocation in it: each device adds the service that carries its lines. No ESP-IDF call
# either, so it builds on a PC too (tools/link)
idf_component_register(
    SRCS "owmc_link.c" "owmc_link_json.c" "owmc_link_session.c"
    INCLUDE_DIRS "include")
