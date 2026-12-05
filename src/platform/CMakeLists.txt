# Adapted from OpenMM2 (GPL-3.0-or-later, same author).
add_library(ma_platform STATIC
    Platform.cpp
    Clock.cpp
    Window.cpp
    Input.cpp
    Dialogs.cpp
    ImGuiPlatform.cpp)
target_link_libraries(ma_platform
    PUBLIC OpenMA::core OpenMA::imgui SDL3::SDL3)
add_library(OpenMA::platform ALIAS ma_platform)
