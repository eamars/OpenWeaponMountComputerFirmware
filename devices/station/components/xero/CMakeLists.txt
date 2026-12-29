# A Garmin Xero C1 Pro's sessions (ADR-040): the protocol that lists and reads them over Bluetooth (xero_link), and a
# session's file with what its shots say (xero_session). No ESP-IDF API is used, so it builds for the Tab5 and on a PC
# (tools/xero, tools/sim) alike.
set(srcs xero_link.c xero_session.c)
if(ESP_PLATFORM)
    idf_component_register(SRCS ${srcs} INCLUDE_DIRS include)
else()
    add_library(xero STATIC ${srcs})
    target_include_directories(xero PUBLIC include)
endif()
