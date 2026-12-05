#include "fmt/EnginePath.h"

#include <vector>

namespace ma::fmt {
namespace {

std::string backslashed(std::string_view path) {
    std::string out(path);
    for (char& c : out)
        if (c == '/')
            c = '\\';
    return out;
}

} // namespace

// The C runtime's _splitpath (replaced), by its documented behaviour.
SplitPath cSplitPath(std::string_view path) {
    SplitPath out;
    std::string_view rest = path;
    if (rest.size() >= 2 && rest[1] == ':') {
        out.drive = std::string(rest.substr(0, 2));
        rest.remove_prefix(2);
    }
    const auto slash = rest.find_last_of("\\/");
    if (slash != std::string_view::npos) {
        out.dir = std::string(rest.substr(0, slash + 1));
        rest.remove_prefix(slash + 1);
    }
    const auto dot = rest.find_last_of('.');
    if (dot != std::string_view::npos) {
        out.ext = std::string(rest.substr(dot));
        rest = rest.substr(0, dot);
    }
    out.name = std::string(rest);
    return out;
}

// MA 0x285f0 Path::Split
SplitPath splitPath(std::string_view path) {
    return cSplitPath(backslashed(path));
}

std::string directoryOf(std::string_view path) {
    const SplitPath s = splitPath(path);
    return s.drive + s.dir;
}

std::string joinPath(std::string_view dir, std::string_view relative) {
    const std::string rel = backslashed(relative);
    const bool absolute = (!rel.empty() && rel[0] == '\\') || (rel.size() >= 2 && rel[1] == ':');
    const std::string whole =
        absolute
            ? rel
            : backslashed(dir) + (dir.empty() || dir.back() == '\\' || dir.back() == '/' ? "" : "\\") + rel;

    std::string prefix;
    std::string_view rest = whole;
    if (rest.size() >= 2 && rest[1] == ':') {
        prefix = std::string(rest.substr(0, 2));
        rest.remove_prefix(2);
    }
    if (!rest.empty() && rest[0] == '\\') {
        prefix += '\\';
        rest.remove_prefix(1);
    }
    std::vector<std::string_view> parts;
    while (!rest.empty()) {
        const auto slash = rest.find('\\');
        const std::string_view part = rest.substr(0, slash);
        rest = slash == std::string_view::npos ? std::string_view{} : rest.substr(slash + 1);
        if (part.empty() || part == ".")
            continue;
        if (part == ".." && !parts.empty() && parts.back() != "..") {
            parts.pop_back();
            continue;
        }
        parts.push_back(part);
    }
    std::string out = prefix;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i)
            out += '\\';
        out += parts[i];
    }
    return out;
}

} // namespace ma::fmt
