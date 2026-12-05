// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/GameData.h"

#include "app/Settings.h"
#include "core/Paths.h"
#include "core/StringUtil.h"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <system_error>

namespace ma::app {
namespace {

std::string joinNames(const std::vector<std::string>& names) {
    std::string out;
    for (const auto& n : names)
        out += (out.empty() ? "" : ", ") + n;
    return out;
}

// TODO(vfs): open the image with the vfs module's XDVDFS reader (partition
// at byte 0 for a rebuilt XISO, 0x18300000 for a full XGD1 dump; volume
// descriptor "MICROSOFT*XBOX*MEDIA" at sector 32 of the partition), check
// requiredDiscFiles() in its root and identify it by default.bak/default.xbe.
// Until then an image is recognised as such and refused with this message.
std::optional<std::string> probeDiscImage(const std::filesystem::path& path) {
    (void)path;
    return "reading disc images is not implemented yet; extract the image (e.g. with extract-xiso or xdvdfs) "
           "and choose the folder";
}

} // namespace

std::string GameSource::describe() const {
    const std::string p = str::fromPath(path);
    return kind == Kind::DiscImage ? std::format("disc image {}", p) : std::format("disc folder {}", p);
}

const std::vector<std::string>& requiredDiscFiles() {
    // default.xbe identifies the disc (read as data only); Common.mgf is the
    // first archive the game loads (local/re/maps/boot.md). The full list
    // follows from the file layer's port.
    static const std::vector<std::string> files = {"default.xbe", "Common.mgf"};
    return files;
}

SourceCheck checkGameSource(const std::filesystem::path& path) {
    SourceCheck r;
    std::error_code ec;
    const std::string shown = str::fromPath(path);
    if (path.empty()) {
        r.message = "no game data location given";
        return r;
    }
    if (std::filesystem::is_regular_file(path, ec)) {
        GameSource s;
        s.kind = GameSource::Kind::DiscImage;
        s.path = path;
        if (const auto error = probeDiscImage(path)) {
            r.message = std::format("{}: {}", shown, *error);
            return r;
        }
        r.source = s;
        r.ok = true;
        r.message = std::format("OK: {}", s.describe());
        return r;
    }
    if (!std::filesystem::is_directory(path, ec)) {
        r.message = std::format("{} does not exist", shown);
        return r;
    }
    GameSource s;
    s.kind = GameSource::Kind::DiscFolder;
    s.path = path;
    for (const std::string& name : requiredDiscFiles()) {
        bool found = false;
        for (const auto& e : std::filesystem::directory_iterator(path, ec)) {
            if (str::iequals(str::fromPath(e.path().filename()), name) && e.is_regular_file(ec)) {
                found = true;
                break;
            }
        }
        if (!found)
            s.missing.push_back(name);
    }
    if (!s.usable()) {
        r.message = std::format("{} does not hold MechAssault's disc files (missing {})", shown,
                                joinNames(s.missing));
        r.source = std::move(s);
        return r;
    }
    r.message = std::format("OK: {}", s.describe());
    r.source = std::move(s);
    r.ok = true;
    return r;
}

std::string configuredGameSource(const Settings& settings) {
    if (!settings.gameSource.empty())
        return settings.gameSource;
    return installDefaultGameSource();
}

std::vector<std::filesystem::path> suggestGameSources() {
    std::vector<std::filesystem::path> roots;
    std::error_code ec;
    roots.push_back(std::filesystem::current_path(ec));
    roots.push_back(paths::executableDir());
#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    if (home && *home)
        for (const char* sub : {"Downloads", "Games", "Documents"})
            roots.push_back(str::toPath(home) / sub);

    std::vector<std::filesystem::path> found;
    auto add = [&](const std::filesystem::path& p) {
        if (std::ranges::find(found, p) == found.end())
            found.push_back(p);
    };
    for (const auto& root : roots) {
        if (root.empty() || !std::filesystem::is_directory(root, ec))
            continue;
        if (checkGameSource(root).ok)
            add(root);
        for (const auto& e : std::filesystem::directory_iterator(root, ec)) {
            const std::string ext = str::lower(str::fromPath(e.path().extension()));
            // Only images the check would take (none until the vfs module
            // reads them), so the list holds nothing that is then refused.
            if (e.is_regular_file(ec) && (ext == ".iso" || ext == ".xiso") && !probeDiscImage(e.path()))
                add(e.path());
            else if (e.is_directory(ec) && checkGameSource(e.path()).ok)
                add(e.path());
        }
    }
    return found;
}

} // namespace ma::app
