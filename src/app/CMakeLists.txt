# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
# ma_app: application logic shared by the executable and its tests.
add_library(ma_app STATIC
    Settings.cpp
    GameData.cpp
    CommandLine.cpp
    Context.cpp
    App.cpp
    SetupScreen.cpp
    GameScreen.cpp
    FrameTiming.cpp)
target_link_libraries(ma_app PUBLIC OpenMA::core OpenMA::vfs OpenMA::platform OpenMA::render OpenMA::input
                                     OpenMA::audio OpenMA::ui OpenMA::imgui
                                     # the ported game (game::registerAll, the game screen's frames)
                                     OpenMA::game)
add_library(OpenMA::app ALIAS ma_app)

add_executable(openma main.cpp)
target_link_libraries(openma PRIVATE ma_app SDL3::SDL3)
set_target_properties(openma PROPERTIES WIN32_EXECUTABLE TRUE)
# OpenMA developer option, off by default so that a built game uses the per-user folders as an installed one does:
# put portable.txt next to the built executable, which keeps its settings, logs and screenshots in "user" there
# instead (src/core/Paths.h). No package takes this file: the portable ZIP adds its own
# (packaging/windows/CPackPortable.cmake).
option(OPENMA_PORTABLE_BUILD "Put portable.txt next to the built openma executable" OFF)
if(OPENMA_PORTABLE_BUILD)
    if(WIN32)
        set(OPENMA_USER_FOLDERS "%APPDATA%\\OpenMA and %LOCALAPPDATA%\\OpenMA")
    else()
        set(OPENMA_USER_FOLDERS "~/.config/openma and ~/.local/share/openma")
    endif()
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/portable.txt" CONTENT
         "This file makes this build of OpenMA portable: settings, logs and screenshots are kept in the \"user\"
folder next to the executable instead of @OPENMA_USER_FOLDERS@.
The build puts it here because it was configured with -DOPENMA_PORTABLE_BUILD=ON; configure with
-DOPENMA_PORTABLE_BUILD=OFF to use the per-user folders.
" @ONLY)
    add_custom_command(TARGET openma POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/portable.txt"
                "$<TARGET_FILE_DIR:openma>/portable.txt"
        VERBATIM)
elseif(EXISTS "${CMAKE_CURRENT_BINARY_DIR}/portable.txt")
    # This build was configured with the option before: remove the portable.txt it put next to the executable, but
    # only that one (the same text as the copy it generated), not one the developer put there by hand.
    add_custom_command(TARGET openma POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DGENERATED=${CMAKE_CURRENT_BINARY_DIR}/portable.txt"
                "-DINSTALLED=$<TARGET_FILE_DIR:openma>/portable.txt"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/RemoveBuildPortable.cmake"
        VERBATIM)
endif()

if(WIN32)
    # The icon is OpenMA's own artwork (packaging/icons/openma.ico) once it
    # exists; until then the executable has only its version resource.
    set(OPENMA_ICON "${PROJECT_SOURCE_DIR}/packaging/icons/openma.ico")
    if(EXISTS "${OPENMA_ICON}")
        set(OPENMA_ICON_RESOURCE "1 ICON \"${OPENMA_ICON}\"")
    else()
        set(OPENMA_ICON_RESOURCE "")
    endif()
    configure_file(openma.rc.in "${CMAKE_CURRENT_BINARY_DIR}/openma.rc" @ONLY)
    target_sources(openma PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/openma.rc")
endif()
if(MINGW)
    # UNICODE is defined project-wide, so SDL3 provides wWinMain.
    target_link_options(openma PRIVATE -municode)
endif()
