// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// matool cat: write a file to stdout, opened the way the game opens it
// (vfs::StreamIO): a path without a drive comes from the packages, found by
// the hash of its absolute path; "D:\..." is a file of the disc.
#include "Command.h"
#include "core/StringUtil.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"

#include <cstdio>
#include <memory>
#include <print>
#include <string>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace ma::tool {
namespace {

int usage() {
    std::println(stderr, "usage: matool cat [[--mgf <archive>]... [--only] | --all] <source> <path>");
    return 2;
}

int cmdCat(std::span<char* const> args) {
    bool only = false, all = false;
    std::vector<std::string> extra, operands;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view a = args[i];
        if (a == "--only")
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
    if (operands.size() != 2 || (only && extra.empty()))
        return usage();
    std::string error;
    auto source = vfs::probeGameSource(str::toPath(operands[0]), &error);
    const auto disc = source ? vfs::openGameSource(*source, &error) : nullptr;
    if (!disc) {
        std::println(stderr, "error: {}", error);
        return 1;
    }
    std::unique_ptr<vfs::FileManager> files;
    if (vfs::path::hasDrive(operands[1])) {
        // A disc path needs no package mounted.
        files = std::make_unique<vfs::FileManager>();
        files->mapDrive('D', disc);
    } else {
        std::vector<std::string> packages = all    ? vfs::packagePaths(*disc)
                                            : only ? std::vector<std::string>()
                                                   : vfs::bootPackagePaths();
        packages.insert(packages.end(), extra.begin(), extra.end());
        files = vfs::mountPackages(*source, packages, false, &error);
        if (!files) {
            std::println(stderr, "error: {}", error);
            return 1;
        }
    }
    vfs::StreamIO stream;
    if (!stream.open(files.get(), operands[1], vfs::StreamIO::kRead)) {
        std::println(stderr, "error: cannot open '{}' (error 0x{:08X})", operands[1], stream.lastError());
        return 1;
    }
    std::vector<std::byte> data(stream.size());
    if (!data.empty() && stream.read(data) != data.size()) {
        std::println(stderr, "error: cannot read '{}' (error 0x{:08X})", stream.name(), stream.lastError());
        return 1;
    }
#ifdef _WIN32
    // The CRT's stdout is in text mode, which writes every 0x0A as CR LF and
    // so corrupts binary files piped or redirected from here.
    std::fflush(stdout);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    std::fwrite(data.data(), 1, data.size(), stdout);
    return 0;
}

const Registrar
    reg({"cat", "[[--mgf <archive>]... [--only] | --all] <source> <path>",
         "write a file to stdout as the game opens it: a package file by its path "
         "(\\text\\english\\credits.mgtext; packages as for ls), or a disc file (D:\\default.xbe)",
         &cmdCat});

} // namespace
} // namespace ma::tool
