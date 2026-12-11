#include "ui/ControlsOptions.h"

#include "input/Bindings.h"

#include <utility>

namespace ma::ui {

void addControlsOptions(OptionList& list, input::ControlSettings& settings, std::function<void()> changed) {
    input::MouseSettings& m = settings.mouse;
    const input::MouseSettings defaults;
    auto notify = [changed = std::move(changed)] {
        if (changed)
            changed();
    };
    auto direct = [&m] { return m.aim == input::MouseAimMode::Direct; };
    auto stick = [&m] { return m.aim == input::MouseAimMode::Stick; };

    list.section("Mouse");
    list.choice(
        "mouseaim", "Mouse aim", {"Direct", "As the right stick"}, [&m] { return static_cast<int>(m.aim); },
        [&m, notify](int v) {
            m.aim = static_cast<input::MouseAimMode>(v);
            notify();
        },
        static_cast<int>(defaults.aim),
        "Direct (OpenMA): the mouse's motion turns the torso and the view, never faster than the 'Mech can. "
        "Or its speed deflects the right stick.");
    // Each slider has a step that lands on its default (the menus offer at most
    // Option::kMaxSliderPositions positions).
    auto slider = [&list, notify](std::string id, std::string label, float lo, float hi, float step,
                                  std::string format, float& field, float fallback,
                                  std::string help) -> Option& {
        return list.slider(
            std::move(id), std::move(label), lo, hi, step, std::move(format), [&field] { return field; },
            [&field, notify](float v) {
                field = v;
                notify();
            },
            fallback, std::move(help));
    };
    auto toggle = [&list, notify](std::string id, std::string label, bool& field, bool fallback,
                                  std::string help) -> Option& {
        return list.toggle(
            std::move(id), std::move(label), [&field] { return field; },
            [&field, notify](bool v) {
                field = v;
                notify();
            },
            fallback, std::move(help), "No", "Yes");
    };
    slider("mousesensitivity", "Sensitivity", 0.25f, 10.0f, 0.25f, "%.2f", m.sensitivity,
           defaults.sensitivity,
           "How far the aim moves for the mouse's motion. Direct aim: 0.05 degrees per count at 1.");
    slider("mousescalex", "Left and right", 0.1f, 4.0f, 0.1f, "x %.2f", m.scaleX, defaults.scaleX,
           "The sensitivity's share for turning the torso.");
    slider("mousescaley", "Up and down", 0.1f, 4.0f, 0.1f, "x %.2f", m.scaleY, defaults.scaleY,
           "The sensitivity's share for looking up and down.");
    list.choice(
            "mousey", "Mouse forward", {"Looks up", "Looks down", "As the game's Invert Y"},
            [&m] { return static_cast<int>(m.lookY); },
            [&m, notify](int v) {
                m.lookY = static_cast<input::MouseLookY>(v);
                notify();
            },
            static_cast<int>(defaults.lookY),
            "Direct aim: what pushing the mouse away does. As the game's Invert Y: the right stick pushed "
            "up, "
            "turned by the profile's Invert Y.")
        .enabled = direct;
    toggle("mouseslowdown", "Aim slow-down over targets", m.slowDown, defaults.slowDown,
           "Direct aim: the game's slow-down of the right stick (to 0.3) while a target is under the reticle "
           "slows the mouse too.")
        .enabled = direct;
    slider("mousesmoothing", "Smoothing", 0.0f, 0.25f, 0.01f, "%.2f s", m.smoothing, defaults.smoothing,
           "As the right stick: how long the stick takes to follow the mouse's speed.")
        .enabled = stick;
    toggle("mouseinverty", "Invert mouse Y", m.invertY, defaults.invertY,
           "As the right stick: moving the mouse forward pulls the stick down (the game's own Invert Y "
           "applies on top).")
        .enabled = stick;
    toggle("mouseraw", "Raw mouse input", m.rawInput, defaults.rawInput,
           "The mouse's own motion, without the system's pointer speed and acceleration.");

    list.section("Gamepads");
    toggle("padvibration", "Gamepad vibration", settings.vibration, true,
           "Sends the game's rumble to the gamepads (the profile's Vibration option decides whether the game "
           "rumbles at all).");
}

} // namespace ma::ui
