# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# Bink movie checker and player (tools/introplay in OpenMM2).
if(TARGET ma_video AND TARGET ma_render)
    add_executable(bikplay main.cpp)
    target_link_libraries(bikplay PRIVATE OpenMA::video OpenMA::render)
    if(MINGW)
        target_link_options(bikplay PRIVATE -municode)
    endif()
endif()
