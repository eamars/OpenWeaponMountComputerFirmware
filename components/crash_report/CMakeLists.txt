# Why this boot began (ADR-005, ADR-024): the reset's reason, and after a crash the tasks the task watchdog waited for
# and the stored core dump's task and call path. The unit's, shared with the planning station (ADR-035)
idf_component_register(
    SRCS "crash_report.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES espcoredump esp_system esp_app_format esp_rom heap log)
target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_core_dump_write")
