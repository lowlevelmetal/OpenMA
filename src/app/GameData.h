// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "vfs/GameSource.h"

#include <memory>
#include <string>

namespace ma::vfs {
class Vfs;
}
namespace ma::xgfx {
class XbeImage;
}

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

// The game's executable read as data from `disc`, the source's root: the
// file the source was identified by (default.bak when present, else
// default.xbe). The original's renderer points at the vertex programs,
// vertex declarations and register-combiner pixel shaders embedded in its own
// .data; the ported renderer reads them from this copy by the same addresses
// (engine::setGameExecutable, engine/render/EmbeddedPrograms.h). Null, with
// `error` filled, when the source names no executable or it cannot be read
// or parsed.
std::shared_ptr<const xgfx::XbeImage> readGameExecutable(const vfs::Vfs& disc, const GameSource& source,
                                                         std::string* error = nullptr);

// OpenMA: gives the ported engine the source's executable
// (readGameExecutable, engine::setGameExecutable). Without it the renderer
// makes none of the original's embedded shaders, and every draw that sets
// one draws with the previous vertex shader instead. False (and `error`)
// when the executable cannot be read or parsed; the engine then has none.
bool useGameExecutable(const vfs::Vfs& disc, const GameSource& source, std::string* error = nullptr);

} // namespace ma::app
