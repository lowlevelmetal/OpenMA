// matool version: the OpenMA version this tool was built from.
#include "Command.h"
#include "core/Version.h"

#include <print>

namespace ma::tool {
namespace {

int cmdVersion(std::span<char* const> args) {
    if (!args.empty()) {
        std::println(stderr, "usage: matool version");
        return 2;
    }
    std::println("{} {}", kProjectName, kProjectVersion);
    return 0;
}

const Registrar reg({"version", "", "print the OpenMA version", &cmdVersion});

} // namespace
} // namespace ma::tool
