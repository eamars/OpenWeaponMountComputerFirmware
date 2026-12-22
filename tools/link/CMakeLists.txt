# The OWMC link's shared part on a PC: link_check, which holds it to link.md's own examples. See link_check.py
cmake_minimum_required(VERSION 3.20)
project(link_check C)
set(LINK ${CMAKE_CURRENT_LIST_DIR}/../../components/owmc_link)
if(MSVC)
    add_compile_options(/utf-8 /W4 /wd4996 /D_CRT_SECURE_NO_WARNINGS)
endif()
add_executable(link_check link_check.c ${LINK}/owmc_link.c ${LINK}/owmc_link_json.c ${LINK}/owmc_link_session.c)
target_include_directories(link_check PRIVATE ${LINK}/include ${LINK})
