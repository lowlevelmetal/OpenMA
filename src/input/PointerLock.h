#pragma once

// OpenMA: when the mouse belongs to the game and when to the menus and the
// desktop (docs/controls.md, "Pointer lock"). The Xbox had no pointer; on a
// PC the game captures the mouse while a mission is played (SDL's relative
// mouse mode: the cursor hidden and kept inside the window, the motion
// unbounded) and lets it go whenever anything else has the screen.
//
// PointerLock is the policy as a state machine, without SDL: the app tells
// it each frame what the game shows and whether the window has the focus
// (app::GameScreen), and applies captured() to the window. Pads (Pads.h)
// owns one and reads it: the mouse moves the aim and presses the
// controller's controls only while it is captured, and the click that
// brought the game back (or one in the moment after the window got the
// focus back) never reaches it.

#include "core/Math.h"

#include <cstdint>

namespace ma::input {

class PointerLock {
public:
    // A click within this long after the window got the focus back is the
    // click that focused it: it is kept from the game until released.
    static constexpr double kFocusGraceSeconds = 0.25;

    struct Inputs {
        // The keyboard and mouse feed a port, no recording plays back and the
        // capture is not turned off (OPENMA_DEBUG_POINTER_LOCK=0).
        bool enabled = true;
        // A mission is being played: the HUD is the top screen with no menu,
        // pause, message box or start wait over it, no loading screen or
        // cut-scene runs, and the keyboard's player gets its input.
        bool gameplay = false;
        // The window has the input focus.
        bool focused = false;
        // The game stands still while the window is in the background
        // ([Game] PauseInBackground, app::Context::gamePaused).
        bool overlay = false;
        // A menu has the screen: the front end's or the pause's (not the
        // HUD, whatever it shows). The keyboard's Start presses B there
        // (Pads.h).
        bool menu = true;
        // The mouse buttons held now (bit n = platform::MouseButton n).
        std::uint32_t buttons = 0;
        // Seconds since the last update.
        double dt = 0.0;
    };

    // This frame's policy. True when captured() changed (the app then turns
    // relative mouse mode on or off).
    bool update(const Inputs& in);

    // The game has the mouse: relative mode on, the cursor hidden.
    bool captured() const { return m_captured; }
    // The last update's `gameplay`.
    bool gameplay() const { return m_gameplay; }
    // The last update's `menu`: a menu has the screen (the keyboard's Escape
    // then presses B, Pads.h). True before the first update.
    bool menu() const { return m_menu; }

    // Per drawn frame (Pads::sample): the buttons held now, less those the
    // game must not see: held when the mouse was captured, or pressed within
    // kFocusGraceSeconds of the window getting the focus back, until they
    // are released.
    std::uint32_t filterButtons(std::uint32_t held);
    std::uint32_t suppressedButtons() const { return m_suppressed; }

    // Back to the start (nothing captured).
    void reset() { *this = PointerLock{}; }

private:
    bool m_captured = false;
    bool m_gameplay = false;
    bool m_menu = true;
    bool m_focused = false;
    double m_grace = 0.0; // seconds of the focus grace left
    std::uint32_t m_suppressed = 0;
    std::uint32_t m_lastHeld = 0;
};

// OpenMA: the mouse pointer as the menus may use it (the input layer's
// pointer(), latched by each Input::Update like the channels). While the
// game has the mouse (PointerLock::captured) it is not free and its buttons
// belong to the game.
struct PointerState {
    bool free = false;          // the cursor is shown and the menus may use it
    bool inside = false;        // the cursor is over the window
    Vec2 position;              // window pixels from the top left (the drawable's)
    Vec2 area;                  // the window's drawable size in pixels (0 when unknown)
    std::uint32_t buttons = 0;  // held, bit n = platform::MouseButton n (only while free)
    std::uint32_t pressed = 0;  // went down since the last Input::Update
    std::uint32_t released = 0; // went up since the last Input::Update
    float wheel = 0.0f;         // notches since the last Input::Update, + away from the user
    bool operator==(const PointerState&) const = default;
};

} // namespace ma::input
