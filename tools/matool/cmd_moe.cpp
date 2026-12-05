// matool moe / db: dump the engine's object streams as indented trees.
//
//   matool moe [--tree] <file>   a Moe entity stream (.wdf, .sdf, .mtb)
//   matool db  [--tree] <file>   a DBNode stream (.ggf, .cbx)
//
// <file> is a file on the host (until the vfs module mounts the archives,
// an extracted archive member). --tree leaves the properties out.
#include "Command.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "moe/DBNodeStream.h"
#include "moe/Dump.h"
#include "moe/EntityStream.h"

#include <cstdio>
#include <print>
#include <string>
#include <string_view>

namespace ma::tool {
namespace {

struct Args {
    bool treeOnly = false;
    const char* file = nullptr;
};

bool parseArgs(std::span<char* const> args, Args& out) {
    for (char* a : args) {
        if (std::string_view(a) == "--tree")
            out.treeOnly = true;
        else if (!out.file)
            out.file = a;
        else
            return false;
    }
    return out.file != nullptr;
}

int cmdMoe(std::span<char* const> args) {
    Args a;
    if (!parseArgs(args, a)) {
        std::println(stderr, "usage: matool moe [--tree] <file>");
        return 2;
    }
    const auto data = file::readBinary(str::toPath(a.file));
    if (!data) {
        std::println(stderr, "{}: cannot read", a.file);
        return 1;
    }
    std::string error;
    const auto stream = moe::readEntityStream(*data, &error);
    if (!stream) {
        std::println(stderr, "{}: {}", a.file, error);
        return 1;
    }
    std::fputs(moe::dumpEntityStream(*stream, {.properties = !a.treeOnly}).c_str(), stdout);
    if (stream->bytesRead != data->size())
        std::println("({} bytes after the stream, not read)", data->size() - stream->bytesRead);
    return 0;
}

int cmdDb(std::span<char* const> args) {
    Args a;
    if (!parseArgs(args, a)) {
        std::println(stderr, "usage: matool db [--tree] <file>");
        return 2;
    }
    const auto data = file::readBinary(str::toPath(a.file));
    if (!data) {
        std::println(stderr, "{}: cannot read", a.file);
        return 1;
    }
    std::string error;
    const auto stream = moe::readDBNodeStream(*data, std::nullopt, &error);
    if (!stream) {
        std::println(stderr, "{}: {}", a.file, error);
        return 1;
    }
    std::fputs(moe::dumpDBNodeStream(*stream, {.properties = !a.treeOnly}).c_str(), stdout);
    if (stream->bytesRead != data->size())
        std::println("({} bytes after the stream, not read)", data->size() - stream->bytesRead);
    return 0;
}

const Registrar regMoe({"moe", "[--tree] <file>",
                        "dump a Moe entity stream (.wdf, .sdf, .mtb) as a tree with class and key names",
                        &cmdMoe});
const Registrar regDb({"db", "[--tree] <file>", "dump a DBNode stream (.ggf, .cbx) as a tree", &cmdDb});

} // namespace
} // namespace ma::tool
