# ma_ui: OpenMA's settings page (an ImGui window of tabs other modules can add to) and its widgets.
add_library(ma_ui STATIC
    SettingsWidgets.cpp
    OptionModel.cpp
    ControlsOptions.cpp
    SettingsPage.cpp
    VideoTab.cpp
    StandardTabs.cpp)
target_link_libraries(ma_ui PUBLIC OpenMA::core OpenMA::platform OpenMA::render OpenMA::input OpenMA::imgui)
add_library(OpenMA::ui ALIAS ma_ui)
