#pragma once

// The Controls tab of OpenMA's settings page, drawn with Dear ImGui: a
// drawing of the Xbox controller showing the chosen port live, the
// bindings with click-to-rebind for the keyboard, the mouse and gamepads,
// which device feeds which port, the mouse's sensitivity, smoothing and
// invert, vibration, and a reset to the defaults. The settings page (ui
// module) hosts it inside its own window and saves the settings when it
// reports a change. All of it is OpenMA's: the original's own Controller
// Settings (stick and button schemes, invert, vibration) stay in its menus.

#include "input/Bindings.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ma::platform {
class Input;
}

namespace ma::input {

class Pads;

// What the page keeps between frames.
struct ControlsPageState {
    int viewPort = -1; // the port the drawing shows; -1 until the page picks one
    std::optional<Control> selected;

    // Rebinding.
    bool capturing = false;
    BindingSlot slot;
    double captureStart = 0.0;
    int captureFrames = 0;
    bool duplicate = false;  // waiting for the player to confirm a duplicate
    BindingSlot duplicateOf; // the slot already using `pending`
    Source pending;
    std::string message;
    double messageUntil = 0.0;
    bool popupButtonHovered = false;
    struct Triggers {
        std::uint32_t padId = 0;
        float left = 0.0f;
        float right = 0.0f;
    };
    std::vector<Triggers> triggers; // each pad's triggers last frame, while capturing
    std::optional<Control> scrollTo;

    // Set when the page changed a setting; the host saves the settings
    // (Pads::saveSettings writes [Controls]) and clears it with
    // takeChanged(). The app also saves them when it closes.
    bool changed = false;

    // True while the page waits for a key or button: the host should keep
    // the keyboard, the mouse and the pads away from the game meanwhile.
    bool capturingInput() const { return capturing; }
    bool takeChanged() { return std::exchange(changed, false); }
};

// Draws the page into the current ImGui window (the host's Controls tab).
// It needs an ImGui frame but no particular window size: it lays out to
// the space it is given.
void drawControlsPage(ControlsPageState& state, Pads& pads, platform::Input& input);

} // namespace ma::input
