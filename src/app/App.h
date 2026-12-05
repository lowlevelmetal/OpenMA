// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "app/CommandLine.h"

namespace ma::app {

// Runs the interactive game: settings, first-run setup, then the game.
// Returns the process exit code.
int run(const CommandLine& cl);

} // namespace ma::app
