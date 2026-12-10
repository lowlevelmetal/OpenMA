#pragma once

// The process's launch data and command line, and the relaunch (boot.md 4.6,
// 5). The original keeps its launch-data store in a singleton (MA 0x00022660
// LaunchStore::Get, 0x00365374, filled at boot from the XBE's launch data by
// MA 0x000225c0) and reads its command line from the store's "cmd" entry
// (MA 0x0001f4f0 CmdLine::Get). Every game session ends with XLaunchNewImage:
// the store is serialised into the next boot's LAUNCH_DATA and the executable
// starts again.
//
// OpenMA: the store lives for the whole process and the relaunch is a soft
// one (GameMain): the App, the World, the menus and the renderer are torn
// down and the static initialisers and main run again with the store as the
// relaunch left it. XLaunchNewImage's callers request it here and carry on;
// the relaunch happens at the end of the game frame.

#include "core/CmdLine.h"
#include "core/LaunchData.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace ma::game::launch {

// MA 0x00022660 LaunchStore::Get: the store (OpenMA: one per process).
LaunchData& store();
// MA 0x0001f4f0 CmdLine::Get's command line: the store's "cmd" string.
CmdLine& commandLine();

// XLaunchNewImage("d:\default.xbe", data): a relaunch with that launch data
// (none: an empty store at the next boot). Only the first request of a game
// frame counts, as XLaunchNewImage never returns.
void requestRelaunch(std::optional<std::vector<std::byte>> launchData);
bool relaunchRequested();
// The request taken (GameMain, which relaunches): its launch data.
std::optional<std::vector<std::byte>> takeRelaunch();

// Everything back to the state of a new process (tests).
void reset();

} // namespace ma::game::launch
