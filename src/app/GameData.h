// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace ma::app {

struct Settings;

// Where the original game's files come from. OpenMA reads them only; it
// never runs, patches or writes the disc's files.
//
// TODO(vfs): this is the app's stand-in until the vfs module provides
// vfs::GameSource / probeGameSource / mountGameSource (XDVDFS image reader,
// identification by the XBE certificate's title id 0x4D530017 read as data
// from default.bak when present, else default.xbe). Then GameSource becomes
// vfs::GameSource, checkGameSource calls vfs::probeGameSource and mounts the
// source to check it is readable, and Context gains the mounted vfs::Vfs.
struct GameSource {
    enum class Kind {
        DiscFolder, // a folder holding the disc's files (an extracted image, a copy from a hard disk)
        DiscImage,  // the disc image: XISO or a full XGD1 dump
    };
    Kind kind = Kind::DiscFolder;
    std::filesystem::path path;
    std::vector<std::string> missing; // required files not found (DiscFolder)

    bool usable() const { return missing.empty(); }
    std::string describe() const;
};

// The files a folder must hold to be taken for MechAssault's disc. Checked
// without regard to case, as the Xbox's file system matches names.
const std::vector<std::string>& requiredDiscFiles();

// Result of validating a user-supplied game data source.
struct SourceCheck {
    bool ok = false;
    std::optional<GameSource> source;
    std::string message; // one line, suitable for UI and installer output
};

SourceCheck checkGameSource(const std::filesystem::path& path);

// The game data source to use: the per-user setting, else the installer default.
std::string configuredGameSource(const Settings& settings);

// Likely game data locations on this computer, for the setup screen: disc
// images (*.iso, *.xiso) and folders holding the disc's files, one level
// deep in the user's Downloads, Games and Documents folders, the current
// folder and the executable's. Only sources checkGameSource accepts are
// listed, so no disc image is until the vfs module reads them. TODO(vfs):
// keep only images whose XDVDFS root holds MechAssault's default.xbe (title
// id 0x4D530017).
std::vector<std::filesystem::path> suggestGameSources();

} // namespace ma::app
