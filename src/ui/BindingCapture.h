#pragma once

// OpenMA: the capture of a new binding for one cell of the key bindings
// page (a control's keyboard and mouse column 0 or 1, or its gamepad
// column), on the input module's rebinding rules (input::Rebinder). The
// page's cell starts it; the app polls it every drawn frame with the
// devices' state and, while it holds them (blocksDevices), keeps the
// keyboard, the mouse and the gamepads from the game, so that the key that
// is being bound does not also act in the menu.
//
// While it waits:
//   * a keyboard or mouse cell takes the first key pressed, mouse button
//     clicked or wheel turn; a gamepad cell the first gamepad button (not
//     Guide) or trigger pulled past half;
//   * Delete clears the cell; Escape (gamepad cell) or a gamepad's B or
//     Back (keyboard cell) cancels; so does waiting kTimeoutSeconds;
//   * a source another control uses is not taken at once (Duplicate): the
//     same source again moves it here (Rebinder::forceAssign), another one
//     is captured instead;
//   * F10, F11 and F12 are refused (they stay OpenMA's).
// The press that starts it is not taken: listening starts with the next
// poll. Once it ends, it holds the devices until nothing is held any more.

#include "input/Bindings.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ma::platform {
class Input;
}

namespace ma::ui {

class BindingCapture {
public:
    static constexpr double kTimeoutSeconds = 10.0;

    enum class Outcome : std::uint8_t {
        None,      // nothing has ended since the last takeOutcome
        Assigned,  // bound
        Moved,     // a duplicate confirmed: bound here, unbound elsewhere
        Cleared,   // the cell emptied
        Cancelled, // left as it was
    };

    // `settings`: the [Controls] settings the bindings live in (null: every
    // capture is cancelled).
    explicit BindingCapture(input::ControlSettings* settings = nullptr) : m_settings(settings) {}
    void setSettings(input::ControlSettings* settings) { m_settings = settings; }

    // Starts waiting for `slot`'s new source (a slot that does not exist is
    // refused: false).
    bool begin(input::BindingSlot slot);
    void cancel();
    // Clears a cell without capturing (the page's X).
    bool clear(input::BindingSlot slot);

    // Every drawn frame: what the devices did (`now`: seconds of a steady
    // clock).
    void poll(const platform::Input& in, double now);

    // Waiting for a source.
    bool active() const { return m_active; }
    input::BindingSlot slot() const { return m_slot; }
    // The source waiting for confirmation (a duplicate), and the slot that
    // has it.
    bool duplicate() const { return m_duplicate; }
    input::Source pending() const { return m_pending; }
    input::BindingSlot duplicateOf() const { return m_duplicateOf; }
    // The seconds left before it gives up (while active).
    double secondsLeft(double now) const;
    // A line for the page: what to press, a refusal, a duplicate to confirm.
    const std::string& message() const { return m_message; }

    // The keyboard, the mouse and the gamepads belong to the capture: it
    // waits, or something pressed while it waited is still held.
    bool blocksDevices() const { return m_active || m_holding; }

    // What ended since the last call (None when nothing did); a change of a
    // binding is to be saved.
    Outcome takeOutcome();

private:
    void finish(Outcome outcome);
    bool anythingHeld(const platform::Input& in) const;

    input::ControlSettings* m_settings = nullptr;
    bool m_active = false;
    bool m_holding = false;
    bool m_started = false; // the first poll since begin has passed
    input::BindingSlot m_slot;
    double m_startTime = -1.0;
    bool m_duplicate = false;
    input::Source m_pending;
    input::BindingSlot m_duplicateOf;
    std::string m_message;
    Outcome m_outcome = Outcome::None;
    struct Triggers {
        std::uint32_t padId = 0;
        float left = 0.0f;
        float right = 0.0f;
    };
    std::vector<Triggers> m_triggers; // each pad's triggers at the last poll
};

} // namespace ma::ui
