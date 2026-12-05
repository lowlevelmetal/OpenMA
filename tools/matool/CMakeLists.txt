# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# Commands live in cmd_*.cpp and register themselves (see Command.h), so a
# module can add commands without touching shared files. Every module that
# exists is linked except app (the executable's shell), so a command may use
# any of them.
file(GLOB matool_commands CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cmd_*.cpp")
add_executable(matool main.cpp ${matool_commands})
target_link_libraries(matool PRIVATE OpenMA::core OpenMA::stb)
foreach(module IN LISTS OPENMA_MODULES)
    if(TARGET ma_${module} AND NOT module STREQUAL "app")
        target_link_libraries(matool PRIVATE ma_${module})
    endif()
endforeach()
