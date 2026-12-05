// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "app/Context.h"

#include <memory>

namespace ma::app {

// First-run setup: lets the player point OpenMA at their game data (the
// disc image or a folder holding the disc's files).
std::unique_ptr<Screen> makeSetupScreen(Context& ctx);

// The game. For now an empty screen that clears the window and says
// "OpenMA"; the ported original's per-frame body (input, the game's state
// machine, its renderer) runs inside it once it exists.
std::unique_ptr<Screen> makeGameScreen(Context& ctx);

} // namespace ma::app
