// matool source: describe a game data source.
//
// PLACEHOLDER until the vfs module lands: it recognises a folder of the
// disc's files by the files every MechAssault disc holds, and says that a
// disc image needs the XDVDFS reader. The vfs work replaces the body with
// vfs::probeGameSource (identification by the XBE certificate's title id,
// the mount, the file list) and adds ls/cat/extract.
#include "Command.h"
#include "core/StringUtil.h"

#include <filesystem>
#include <print>
#include <system_error>

namespace ma::tool {
namespace {

int cmdSource(std::span<char* const> args) {
    if (args.size() != 1) {
        std::println(stderr, "usage: matool source <source>");
        return 2;
    }
    const std::filesystem::path path = str::toPath(args[0]);
    std::error_code ec;
    if (std::filesystem::is_regular_file(path, ec)) {
        std::println(
            "{}: a file of {} bytes; reading disc images needs the vfs module (XDVDFS), not built yet",
            args[0], std::filesystem::file_size(path, ec));
        return 1;
    }
    if (!std::filesystem::is_directory(path, ec)) {
        std::println(stderr, "{}: no such file or folder", args[0]);
        return 1;
    }
    int found = 0;
    for (const char* name : {"default.xbe", "default.bak", "Common.mgf"}) {
        // The disc's names are matched without regard to case.
        bool present = false;
        for (const auto& e : std::filesystem::directory_iterator(path, ec))
            if (str::iequals(str::fromPath(e.path().filename()), name))
                present = true;
        std::println("  {:<12} {}", name, present ? "present" : "missing");
        found += present ? 1 : 0;
    }
    std::println("{}: {}", args[0],
                 found >= 2 ? "looks like a folder of the disc's files" : "not a MechAssault disc folder");
    return found >= 2 ? 0 : 1;
}

const Registrar reg({"source", "<source>", "describe a game data source (placeholder until the vfs module)",
                     &cmdSource});

} // namespace
} // namespace ma::tool
