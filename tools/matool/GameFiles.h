#pragma once

// Finding the game's files on disk for matool's scene commands: the names in
// .node, .mesh and .mat files are relative engine paths ("Meshes/x.mesh",
// "..\Materials\y.mat") whose case need not match the unpacked files. A
// GameFiles has a root folder (an unpacked archive, say Mission01.mgf) and
// further folders searched after it (Common.mgf, which every level mounts
// first); engine paths are relative to the root. Without a root, engine paths
// are absolute paths of the host (with '\' separators).

#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/EnginePath.h"
#include "fmt/SceneFile.h"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace ma::tool {

class GameFiles {
public:
    std::optional<std::filesystem::path> root;
    std::vector<std::filesystem::path> also;

    // The engine path of a file named on the command line: relative to the
    // root when there is one (an OS path inside the root, or already an
    // archive path), else the absolute path with '\' separators.
    std::string enginePath(std::string_view arg) const {
        const std::filesystem::path p = str::toPath(arg);
        std::error_code ec;
        if (root) {
            const auto abs = std::filesystem::absolute(p, ec);
            const auto rel = std::filesystem::relative(abs, std::filesystem::absolute(*root, ec), ec);
            const std::string s = str::fromPath(rel);
            if (!ec && !s.empty() && !s.starts_with(".."))
                return backslashed(s);
            return backslashed(arg);
        }
        return backslashed(str::fromPath(std::filesystem::absolute(p, ec)));
    }

    // The host file for an engine path, matching each name without case.
    std::optional<std::filesystem::path> find(std::string_view enginePath) const {
        std::string rel(enginePath);
        for (char& c : rel)
            if (c == '\\')
                c = '/';
        if (!root) {
            // A host path: "/..." or, on Windows, "X:/...".
            if (rel.size() >= 2 && rel[1] == ':')
                return resolve(str::toPath(rel.substr(0, 2) + "/"),
                               std::string_view(rel).substr(std::min<std::size_t>(3, rel.size())));
            return resolve("/", rel);
        }
        if (auto hit = resolve(*root, rel))
            return hit;
        for (const auto& dir : also)
            if (auto hit = resolve(dir, rel))
                return hit;
        return std::nullopt;
    }

    std::optional<std::vector<std::byte>> read(std::string_view enginePath) const {
        const auto path = find(enginePath);
        if (!path)
            return std::nullopt;
        const auto file = OsFile::open(*path);
        if (!file)
            return std::nullopt;
        return file->readAll();
    }

    fmt::NodeSource nodeSource() const {
        fmt::NodeSource source;
        source.read = [this](const std::string& path) { return read(path); };
        source.exists = [this](const std::string& path) { return find(path).has_value(); };
        return source;
    }

private:
    static std::string backslashed(std::string_view s) {
        std::string out(s);
        for (char& c : out)
            if (c == '/')
                c = '\\';
        return out;
    }

    static std::optional<std::filesystem::path> resolve(const std::filesystem::path& base,
                                                        std::string_view rel) {
        std::filesystem::path at = base;
        std::error_code ec;
        while (!rel.empty()) {
            const auto slash = rel.find('/');
            const std::string_view part = rel.substr(0, slash);
            rel = slash == std::string_view::npos ? std::string_view{} : rel.substr(slash + 1);
            if (part.empty() || part == ".")
                continue;
            if (part == "..") {
                at = at.parent_path();
                continue;
            }
            const std::filesystem::path exact = at / str::toPath(part);
            if (std::filesystem::exists(exact, ec)) {
                at = exact;
                continue;
            }
            bool found = false;
            for (const auto& e : std::filesystem::directory_iterator(at, ec)) {
                if (str::iequals(str::fromPath(e.path().filename()), part)) {
                    at = e.path();
                    found = true;
                    break;
                }
            }
            if (!found)
                return std::nullopt;
        }
        if (!std::filesystem::is_regular_file(at, ec))
            return std::nullopt;
        return at;
    }
};

// Parses "--root <dir>" and "--also <dir>" out of `args`; the rest stay in
// `rest`. False on a missing value.
inline bool parseGameFileOptions(std::span<char* const> args, GameFiles& files,
                                 std::vector<std::string>& rest) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view a = args[i];
        if (a == "--root" || a == "--also") {
            if (i + 1 >= args.size())
                return false;
            const std::filesystem::path dir = str::toPath(args[++i]);
            if (a == "--root")
                files.root = dir;
            else
                files.also.push_back(dir);
        } else {
            rest.emplace_back(a);
        }
    }
    return true;
}

} // namespace ma::tool
