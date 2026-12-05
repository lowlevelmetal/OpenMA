// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "vfs/GameSource.h"

#include <string>

namespace ma::app {

struct Settings;

// Where the original game's files come from (the disc image or a folder of
// the disc's files) is the vfs module's: vfs::GameSource, identified by the
// XBE certificate's title id read as data, and vfs::checkGameSource, which
// also opens the source and its boot archives. OpenMA reads them only; it
// never runs, patches or writes the disc's files.
using vfs::checkGameSource;
using vfs::GameSource;
using vfs::SourceCheck;
using vfs::suggestGameSources;

// The game data source to use: the per-user setting, else the installer default.
std::string configuredGameSource(const Settings& settings);

} // namespace ma::app
