#pragma once

// The keyboard and mouse settings of [Controls] (input::ControlSettings,
// docs/controls.md) as the settings model's option rows (OptionModel.h),
// for any page that lists options: OpenMA's options menu shows them as it
// shows the other sections' rows. The bindings, the ports and the gamepads
// stay on the input module's Controls page (input/ControlsPage.h), which
// edits the same settings. All of them are OpenMA's: the original has no
// mouse, and its own controller options (invert, vibration, the schemes)
// are the player profile's ([Game] for a new profile).

#include "ui/OptionModel.h"

#include <functional>

namespace ma::input {
struct ControlSettings;
}

namespace ma::ui {

// Adds the mouse's rows (aim, sensitivity, the two axes' scales, direct
// aim's up and down and slow-down, the stick mode's smoothing and invert,
// raw input) and the gamepads' vibration to `list`, bound to `settings`
// (which must outlive the list). `changed` runs after a row changed a value
// (the host saves [Controls]). Ids: "mouseaim", "mousesensitivity",
// "mousescalex", "mousescaley", "mousey", "mouseslowdown",
// "mousesmoothing", "mouseinverty", "mouseraw", "padvibration".
void addControlsOptions(OptionList& list, input::ControlSettings& settings, std::function<void()> changed);

} // namespace ma::ui
