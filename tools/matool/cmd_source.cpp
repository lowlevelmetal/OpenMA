// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// matool source: identify a game data source (vfs::probeGameSource), or list
// the sources found on this computer.
#include "Command.h"
#include "core/StringUtil.h"
#include "vfs/GameSource.h"

#include <algorithm>
#include <print>

namespace ma::tool {
namespace {

int cmdSource(std::span<char* const> args) {
    if (args.empty()) {
        const auto found = vfs::suggestGameSources();
        if (found.empty())
            std::println(stderr, "no MechAssault disc image or folder found in the usual places");
        for (const auto& p : found)
            std::println("{}", str::fromPath(p));
        return found.empty() ? 1 : 0;
    }
    if (args.size() != 1) {
        std::println(stderr, "usage: matool source [<source>]");
        return 2;
    }
    std::string error;
    auto source = vfs::probeGameSource(str::toPath(args[0]), &error);
    if (!source) {
        std::println(stderr, "error: {}", error);
        return 1;
    }
    std::println("{}", source->describe());
    if (source->kind == vfs::GameSource::Kind::DiscImage)
        std::println("  XDVDFS game partition at 0x{:x}", source->partitionOffset);
    if (source->identity)
        std::println("  identified by {}: \"{}\", title id 0x{:08X} ({}), version 0x{:08X}, disk {}",
                     source->identityFile, source->identity->titleName, source->identity->titleId,
                     vfs::formatTitleId(source->identity->titleId), source->identity->version,
                     source->identity->diskNumber);
    for (const std::string& name : vfs::requiredDiscFiles()) {
        const bool missing = std::ranges::find(source->missing, name) != source->missing.end();
        std::println("  {:<18} {}", name, missing ? "MISSING" : "present");
    }
    if (!source->usable()) {
        std::println("not usable: {}", source->problem());
        return 1;
    }
    // The full check: the source opens and the boot archives read.
    const auto check = vfs::checkGameSource(str::toPath(args[0]));
    if (check.ok && check.source && check.source->files)
        std::println("  archives: {}", vfs::packagePaths(*check.source->files).size());
    std::println("{}", check.message);
    return check.ok ? 0 : 1;
}

const Registrar reg({"source", "[<source>]",
                     "identify a game data source (no argument: list the sources found on this computer)",
                     &cmdSource});

} // namespace
} // namespace ma::tool
