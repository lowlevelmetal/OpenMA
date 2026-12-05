// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// (The shape of the game source probe, its check and the setup screen's
// suggestions; the sources themselves are MechAssault's.)
#pragma once

// Where the original game's files come from: the Xbox disc image, or a folder
// holding the disc's files (an extracted image, a copy on a hard disk).
// OpenMA reads them only; it never runs, patches or writes the disc's files.

#include "vfs/FileSystem.h"
#include "vfs/XbeIdentity.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ma::vfs {

class FileManager;
class Vfs;

// MechAssault's title id in the XBE certificate ("MS", game 0x0017).
inline constexpr std::uint32_t kMechAssaultTitleId = 0x4D530017;

struct GameSource {
    enum class Kind {
        DiscFolder, // a folder holding the disc's files
        DiscImage,  // the disc image: an XISO or a full dump
    };
    Kind kind = Kind::DiscFolder;
    std::filesystem::path path;
    std::uint64_t partitionOffset = 0; // DiscImage: where the game partition starts

    // The executable the disc was identified by, read as data only:
    // default.bak when present (the original kept next to a media-patched
    // default.xbe), else default.xbe. Empty when neither was found.
    std::string identityFile;
    std::optional<XbeIdentity> identity;
    std::string identityError; // why the identity file could not be read

    // Required files the source lacks (requiredDiscFiles() names).
    std::vector<std::string> missing;

    // The disc's files, the source's root as a file system. Set for an image
    // by probeGameSource (which reads its directories anyway), for a folder
    // by openGameSource / checkGameSource.
    std::shared_ptr<const FileSystem> files;

    bool identified() const { return identity && identity->titleId == kMechAssaultTitleId; }
    bool usable() const { return identified() && missing.empty(); }
    // "disc image <path>" or "disc folder <path>", with the title when known.
    std::string describe() const;
    // Why the source is not usable ("" when it is).
    std::string problem() const;
};

// The files besides the executable a source must hold to be taken for
// MechAssault's disc, '/'-separated and matched without regard to case:
// the archives mounted at boot (Common.mgf, text.mgf, movies.mgf) and the
// sound effects bank the game opens directly.
const std::vector<std::string>& requiredDiscFiles();

// Identifies what `path` is: a folder of the disc's files or a disc image.
// Returns std::nullopt (and sets `error`) when it is neither; a source that
// is recognised but not usable (another title, files missing) is returned
// with identity/missing filled in. Cheap for folders: only the required
// files and the executable are looked at.
std::optional<GameSource> probeGameSource(const std::filesystem::path& path, std::string* error = nullptr);

// The source's root as a file system (a vfs::DirectoryFs or the disc image),
// also stored in `source.files`. nullptr (and `error`) when it cannot be read.
std::shared_ptr<const FileSystem> openGameSource(GameSource& source, std::string* error = nullptr);

// Mounts the source's root into `vfs`.
bool mountGameSource(Vfs& vfs, GameSource& source, std::string* error = nullptr);

// The archives the front end runs with, as drive paths in the order the
// game mounts them: D:\Movies.mgf and D:\Text.mgf at boot
// (MA 0x000c7710 World::MountCoreArchives), D:\Common.mgf once the intro has
// cached it (MA 0x00011f40). A level's archive comes after them.
const std::vector<std::string>& bootPackagePaths();

// Every .mgf archive at the root of the disc's files, as drive paths: the
// boot ones in bootPackagePaths() order, then the others (the levels', which
// the game mounts one at a time) by name.
std::vector<std::string> packagePaths(const FileSystem& disc);

// OpenMA, for tools and tests: a file manager with D: mapped to the source
// and `packages` mounted in order (drive paths, or names at the disc's
// root). With `keepPaths`, the records keep their stored paths
// (FileManager::setKeepPaths). nullptr (and `error`) when the source or a
// package cannot be read.
std::unique_ptr<FileManager> mountPackages(GameSource& source, const std::vector<std::string>& packages,
                                           bool keepPaths, std::string* error = nullptr);

// Result of validating a user-supplied game data source.
struct SourceCheck {
    bool ok = false;
    std::optional<GameSource> source; // set when the path was recognised at all
    std::string message;              // one line, suitable for UI and installer output
};

// Probes `path`, then opens the source and the archives the game mounts at
// boot (their headers and file tables) to check they are readable. When ok,
// `source->files` is the opened source.
SourceCheck checkGameSource(const std::filesystem::path& path);

// Likely game data locations on this computer, for the setup screen: disc
// images (*.iso, *.xiso) and folders of the disc's files, one level deep in
// the user's Downloads, Games and Documents folders, the current folder and
// the executable's. Only usable sources are listed.
std::vector<std::filesystem::path> suggestGameSources();

} // namespace ma::vfs
