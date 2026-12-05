// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// matool extract: copy files out of a game data source: the packages' files
// as the game sees them (the newest of a path winning), or the disc's own
// files with --disc. Paths keep the case the archives store them in.
#include "Command.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/Glob.h"

#include <algorithm>
#include <print>
#include <string>
#include <vector>

namespace ma::tool {
namespace {

int usage() {
    std::println(
        stderr,
        "usage: matool extract [--disc | [--mgf <archive>]... [--only] | --all] <source> <outdir> [glob]");
    return 2;
}

int cmdExtract(std::span<char* const> args) {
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
    if (operands.size() < 2 || operands.size() > 3 || (only && extra.empty()))
        return usage();
    const std::filesystem::path outDir = str::toPath(operands[1]);
    std::string glob = operands.size() > 2 ? operands[2] : "";
    std::string error;
    auto source = vfs::probeGameSource(str::toPath(operands[0]), &error);
    const auto files = source ? vfs::openGameSource(*source, &error) : nullptr;
    if (!files) {
        std::println(stderr, "error: {}", error);
        return 1;
    }
    int count = 0, failures = 0;
    auto save = [&](const std::string& path, const std::shared_ptr<RandomAccessFile>& file) {
        // A name from a damaged archive must not lead out of the folder.
        const auto parts = str::split(path, '/');
        if (std::ranges::any_of(parts, [](std::string_view p) {
                return p.empty() || p == "." || p == ".." || p.find(':') != std::string_view::npos;
            })) {
            std::println(stderr, "skipped: {}", path);
            ++failures;
            return;
        }
        std::vector<std::byte> data = file ? file->readAll() : std::vector<std::byte>();
        if (!file || data.size() != file->size() || !file::writeAtomic(outDir / str::toPath(path), data)) {
            std::println(stderr, "failed: {}", path);
            ++failures;
            return;
        }
        ++count;
    };

    if (disc) {
        std::ranges::replace(glob, '\\', '/');
        while (glob.starts_with('/'))
            glob.erase(0, 1);
        std::vector<std::string> paths;
        files->forEachFile([&](const vfs::EntryInfo& e) {
            if (glob.empty() || vfs::globMatch(glob, e.path))
                paths.push_back(e.path);
        });
        std::ranges::sort(paths);
        for (const auto& p : paths)
            save(p, files->open(p));
    } else {
        std::vector<std::string> packages = all    ? vfs::packagePaths(*files)
                                            : only ? std::vector<std::string>()
                                                   : vfs::bootPackagePaths();
        packages.insert(packages.end(), extra.begin(), extra.end());
        const auto manager = vfs::mountPackages(*source, packages, true, &error);
        if (!manager) {
            std::println(stderr, "error: {}", error);
            return 1;
        }
        std::ranges::replace(glob, '/', '\\');
        if (!glob.empty() && glob.front() != '\\' && glob.front() != '*')
            glob.insert(0, "\\");
        for (const auto& r : manager->records()) {
            if (r.path.empty() || (!glob.empty() && !vfs::globMatch(glob, r.path)))
                continue;
            // "\Text\English\Credits.mgText" -> Text/English/Credits.mgText
            std::string relative = r.path.substr(1);
            std::ranges::replace(relative, '\\', '/');
            save(relative, manager->openRecord(r));
        }
    }
    std::println("extracted {} files to {}", count, operands[1]);
    return failures ? 1 : 0;
}

const Registrar reg({"extract", "[--disc | [--mgf <archive>]... [--only] | --all] <source> <outdir> [glob]",
                     "extract the files as the game finds them in its packages (as for ls) or, with --disc, "
                     "the disc's files; all of them or those matching glob",
                     &cmdExtract});

} // namespace
} // namespace ma::tool
