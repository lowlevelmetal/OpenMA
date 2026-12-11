#pragma once

// OpenMA: the mouse in the GoGui menus (not in the original, whose menus
// read only the pads). The app tells it, every drawn frame, where the free
// pointer is in the 640x480 screen the components' viewports are in (the
// window's pixels mapped through the scaling the game's 2D layer is drawn
// with) and what its buttons and wheel did; the current screen takes what
// happened since the last game frame once per game frame
// (MAGoGuiDispatch::processPointer, unit G32) and hovers, clicks and scrolls
// its components with it. A game frame that does not come within
// kMaxWindowSeconds drops the clicks and turns of that time (a click made
// while a level loads does not land on the next screen).
//
// The pointer is unavailable while a recording plays back
// (OPENMA_DEBUG_INPUT_PLAYBACK: the menus then see only the recorded pads),
// while a new key binding is being captured, while the window is in the
// background, and while the game has captured the mouse to aim with it
// (input::PointerLock), so it never feeds a game frame anything a recording
// does not hold.

#include "core/Vector.h"

#include <cstdint>

namespace ma::engine {

// What the pointer did since a game frame last took it.
struct PointerFrame {
    bool available = false; // a free pointer over the window
    Vec2 position;          // in the 640x480 screen
    bool moved = false;     // it moved since the last frame took it
    bool leftDown = false;  // the left button is held now
    int leftPresses = 0;    // the left button went down
    int leftReleases = 0;   // the left button came up
    int rightReleases = 0;  // the right button came up (back)
    int wheel = 0;          // wheel notches, positive away from the player
    int port = 0;           // the port (1-4) the keyboard and mouse play as, 0 for none
};

class GoGuiPointer {
public:
    // The longest the clicks wait for a game frame to take them.
    static constexpr double kMaxWindowSeconds = 0.25;

    // The app, every drawn frame: the pointer in the 640x480 screen, the
    // buttons held and pressed this frame, the wheel's turn (notches), the
    // keyboard and mouse's port (1-4, 0 for none) and the frame's seconds.
    // Unavailable: everything since the last take is dropped (the position
    // is kept: the pointer back where it was is not a move), and a button
    // held meanwhile is no click when it is let go once the pointer is back
    // (the fire button of a game that had the mouse, the click that brought
    // the window back).
    static void feed(bool available, Vec2 position, bool leftDown, bool leftPressed, bool rightDown,
                     bool rightPressed, float wheel, int port, double dt);
    // A game frame: what happened since the last take (the presses, releases
    // and turns are taken; the position and the held button stay).
    static PointerFrame take();
    // What the next take would answer, without taking it.
    static const PointerFrame& peek();
    // Back to an unavailable pointer with nothing pending (tests, a new game).
    static void reset();
    // The pointer was put at `position` rather than moved there (the cursor
    // placed in the middle of the window as the game lets the captured mouse
    // go for a menu): the next feed from there is not a move.
    static void place(Vec2 position);

    // The current screen takes the pointer (a menu, not the HUD): set by the
    // screen's game frame (MAGoGuiDispatch::update). The app can free the
    // pointer for the menus by it.
    static void setMenuWantsPointer(bool on);
    static bool menuWantsPointer();
};

} // namespace ma::engine
