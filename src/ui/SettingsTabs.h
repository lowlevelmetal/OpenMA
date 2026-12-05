#pragma once

// The standard tabs of the settings page (ui/SettingsPage.h addStandardTabs), with what each keeps from one
// frame to the next. Internal to the ui module.

#include "platform/Window.h"
#include "ui/SettingsPage.h"

#include <future>
#include <optional>
#include <string>
#include <vector>

namespace ma::ui {

struct VideoTabState {
    std::vector<platform::DisplayInfo> displays; // read again each time the tab appears
};

struct AudioTabState {
    std::vector<std::string> devices; // read again each time the tab appears
};

struct GameDataTabState {
    std::future<GameDataHooks::Check> checking;
    std::optional<GameDataHooks::Check> result;
};

void drawVideoTab(TabContext& t, VideoTabState& state);
void drawAudioTab(TabContext& t, AudioTabState& state);
void drawControlsPlaceholderTab(TabContext& t);
void drawGameTab(TabContext& t);
void drawGameDataTab(TabContext& t, GameDataTabState& state);
void drawAdvancedTab(TabContext& t);

} // namespace ma::ui
