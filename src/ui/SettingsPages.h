#pragma once

// The rows of each page of OpenMA's options (SettingsModel::page builds them
// with these). Each value row changes the app state SettingsModel's context
// points at; the screen that shows it marks the model changed after a row
// changed (SettingsModel::markChanged) and saves when it is left. Internal to
// the ui module and its tests.

#include "ui/OptionModel.h"

namespace ma::ui {

class SettingsModel;

// The renderer, the window and the display mode, vsync and the frame rate,
// the picture (aspect, render scale, multisampling, filtering, gamma, the
// menus' scaling). The window's size follows a window resized by hand.
OptionList videoPage(SettingsModel& model);
// The keyboard and mouse's port, the mouse as the right stick, the
// gamepads' ports and vibration, the way to the key bindings.
OptionList controlsPage(SettingsModel& model);
// One binding row per control of the virtual Xbox controller, then a reset.
OptionList keyBindingsPage(SettingsModel& model);
// The sound output (master volume, speakers, device) and the language,
// OpenMA's game options, what a new profile starts with, the development
// options, the game data and the files. `inGame`: no change of the game
// data (it would end the game).
OptionList advancedPage(SettingsModel& model, bool inGame);

// The ids every page's last row has: its reset to the defaults. A Controls
// page row that opens the key bindings page has the id kKeyBindingsId.
inline constexpr const char* kResetId = "reset";
inline constexpr const char* kKeyBindingsId = "keybindings";

} // namespace ma::ui
