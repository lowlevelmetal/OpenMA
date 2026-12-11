# ma_ui: OpenMA's settings as pages of rows (the model the game's own option screens show), the capture of a new
# key binding, and the debug overlays (Dear ImGui, kept private: the modules above see no ImGui through ui).
add_library(ma_ui STATIC
    OptionModel.cpp
    BindingCapture.cpp
    ControlsOptions.cpp
    SettingsModel.cpp
    SettingsPages.cpp
    DebugOverlays.cpp)
target_link_libraries(ma_ui PUBLIC OpenMA::core OpenMA::platform OpenMA::render OpenMA::input
                            PRIVATE OpenMA::imgui)
add_library(OpenMA::ui ALIAS ma_ui)
