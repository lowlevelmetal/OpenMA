// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// matool ls: list the files of a game data source as the game sees them (the
// packages' files, found by path hash, the newest of a path winning), or the
// disc's own files with --disc.
#include "Command.h"
#include "core/StringUtil.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/Glob.h"
#include "vfs/MgfArchive.h"

#include <algorithm>
#include <print>
#include <string>
#include <vector>

namespace ma::tool {
namespace {

int usage() {
    std::println(stderr, "usage: matool ls [--disc | [--mgf <archive>]... [--only] | --all] <source> [glob]");
    return 2;
}

int cmdLs(std::span<char* const> args) {
    bool disc = false, only = false, all = false;
    std::vector<std::string> extra, operands;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view a = args[i];
        if (a == "--disc")
            disc = true;
        else if (a == "--only")
            only = true;
        else if (a == "--all")
            all = true;
        else if (a == "--mgf" && i + 1 < args.size())
            extra.emplace_back(args[++i]);
        else if (a.starts_with("--"))
            return usage();
        else
            operands.emplace_back(a);
    }
    if (operands.empty() || operands.size() > 2 || (only && extra.empty()))
        return usage();
    const std::string pattern = operands.size() > 1 ? operands[1] : "";
    std::string error;
    auto source = vfs::probeGameSource(str::toPath(operands[0]), &error);
    if (!source) {
        std::println(stderr, "error: {}", error);
        return 1;
    }
    const auto files = vfs::openGameSource(*source, &error);
    if (!files) {
        std::println(stderr, "error: {}", error);
        return 1;
    }

    if (disc) {
        // The disc's paths are '/'-separated without a leading one.
        std::string glob = pattern;
        std::ranges::replace(glob, '\\', '/');
        while (glob.starts_with('/'))
            glob.erase(0, 1);
        std::vector<vfs::EntryInfo> entries;
        files->forEachFile([&](const vfs::EntryInfo& e) {
            if (glob.empty() || vfs::globMatch(glob, e.path))
                entries.push_back(e);
        });
        std::ranges::sort(entries, {}, &vfs::EntryInfo::path);
        for (const auto& e : entries)
            std::println("{:>10}  {}", e.size, e.path);
        return 0;
    }

    // The packages the front end runs with, then any level's on top, as the
    // game mounts them; or only those named; or every archive on the disc.
    std::vector<std::string> packages = all    ? vfs::packagePaths(*files)
                                        : only ? std::vector<std::string>()
                                               : vfs::bootPackagePaths();
    packages.insert(packages.end(), extra.begin(), extra.end());
    const auto manager = vfs::mountPackages(*source, packages, true, &error);
    if (!manager) {
        std::println(stderr, "error: {}", error);
        return 1;
    }
    // Globs are written with either slash; the game's paths use '\', and one
    // without a leading '\' matches from the root too.
    std::string glob = pattern;
    std::ranges::replace(glob, '/', '\\');
    if (!glob.empty() && glob.front() != '\\' && glob.front() != '*')
        glob.insert(0, "\\");
    std::vector<std::pair<std::string, const vfs::FileManager::Record*>> shown;
    for (const auto& r : manager->records())
        if (glob.empty() || vfs::globMatch(glob, r.path))
            shown.emplace_back(str::lower(r.path), &r);
    std::ranges::sort(shown, {}, &decltype(shown)::value_type::first);
    for (const auto& [key, r] : shown)
        std::println("{:>10}  {:08x}  {:<20}  {}", r->size, r->hash, manager->packages()[r->package].name,
                     r->path);
    return 0;
}

const Registrar reg({"ls", "[--disc | [--mgf <archive>]... [--only] | --all] <source> [glob]",
                     "list the files as the game finds them in its packages (Movies, Text and Common, then "
                     "each --mgf; --only: just the --mgf ones; --all: every archive), or the disc's files "
                     "with --disc",
                     &cmdLs});

} // namespace
} // namespace ma::tool
