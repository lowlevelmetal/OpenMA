// matool source: describe a game data source.
//
// PLACEHOLDER until the vfs module lands: it recognises a folder of the
// disc's files by the files the app requires (default.xbe and Common.mgf,
// app::requiredDiscFiles), notes a default.bak (the original XBE kept next
// to a media-patched default.xbe), and says that a disc image needs the
// XDVDFS reader. The vfs work replaces the body with
// vfs::probeGameSource (identification by the XBE certificate's title id,
// the mount, the file list) and adds ls/cat/extract.
#include "Command.h"
#include "core/StringUtil.h"

#include <filesystem>
#include <print>
#include <system_error>
#include <utility>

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
    bool usable = true;
    for (const auto& [name, required] :
         {std::pair{"default.xbe", true}, {"Common.mgf", true}, {"default.bak", false}}) {
        // The disc's names are matched without regard to case.
        bool present = false;
        for (const auto& e : std::filesystem::directory_iterator(path, ec))
            if (str::iequals(str::fromPath(e.path().filename()), name) && e.is_regular_file(ec))
                present = true;
        std::println("  {:<12} {}", name, present ? "present" : required ? "missing" : "absent (optional)");
        usable = usable && (present || !required);
    }
    std::println("{}: {}", args[0],
                 usable ? "looks like a folder of the disc's files" : "not a MechAssault disc folder");
    return usable ? 0 : 1;
}

const Registrar reg({"source", "<source>", "describe a game data source (placeholder until the vfs module)",
                     &cmdSource});

} // namespace
} // namespace ma::tool
