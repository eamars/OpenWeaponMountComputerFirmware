# The texts the station serves an agent (ADR-035, agent.md), compiled into the firmware and into tools/sim alike: the
# guide, the match file's format and the interface's paths. st_texts(<file.c>) writes them as C arrays, each ended by a
# 0, with its length (st_text_<name>, st_text_<name>_len); a change to one of the files configures the build again.
set(ST_TEXTS_STATION ${CMAKE_CURRENT_LIST_DIR}/..)

function(st_texts out)
    set(adr ${ST_TEXTS_STATION}/../../docs/developments_plans/ADR-035-planning_station)
    set(files guide ${adr}/agent_guide.md schema ${adr}/match.schema.json
              paths ${ST_TEXTS_STATION}/main/services/st_api_paths.json)
    set(c "/* Written by devices/station/cmake/st_texts.cmake from the files it names: change those, not this */\n")
    string(APPEND c "#include <stddef.h>\n")
    while(files)
        list(POP_FRONT files name file)
        file(READ ${file} hex HEX)
        string(LENGTH "${hex}" n)
        math(EXPR n "${n} / 2")
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," hex "${hex}")
        string(APPEND c "const char st_text_${name}[] = {${hex}0};\nconst size_t st_text_${name}_len = ${n};\n")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${file})
    endwhile()
    file(CONFIGURE OUTPUT ${out} CONTENT "${c}" @ONLY)
endfunction()
