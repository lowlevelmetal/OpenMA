// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// (The shape of the game source probe and of the setup screen's suggestions.)
#include "vfs/GameSource.h"

#include "core/Log.h"
#include "core/Paths.h"
#include "core/StringUtil.h"
#include "vfs/DirectoryFs.h"
#include "vfs/FileManager.h"
#include "vfs/MgfArchive.h"
#include "vfs/Vfs.h"
#include "vfs/XdvdfsImage.h"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <system_error>

namespace ma::vfs {
namespace {

// The XBE's image header holds the certificate; this is far more than any
// header needs (MechAssault's is under 4 KiB).
constexpr std::size_t kXbeHeaderRead = 0x10000;

void setError(std::string* error, std::string msg) {
    if (error)
        *error = std::move(msg);
}

std::string joinNames(const std::vector<std::string>& names) {
    std::string out;
    for (const auto& n : names)
        out += (out.empty() ? "" : ", ") + n;
    return out;
}

// A file or folder under `dir` by a '/'-separated relative path, each name
// matched without regard to case (the Xbox's rule) on any host.
std::optional<std::filesystem::path> findHostPath(const std::filesystem::path& dir,
                                                  std::string_view relative) {
    std::filesystem::path current = dir;
    std::error_code ec;
    for (std::string_view name : str::split(relative, '/')) {
        const std::filesystem::path exact = current / str::toPath(name);
        if (std::filesystem::exists(exact, ec)) {
            current = exact;
            continue;
        }
        bool found = false;
        for (std::filesystem::directory_iterator it(current, ec), end; !ec && it != end; it.increment(ec)) {
            if (str::iequals(str::fromPath(it->path().filename()), name)) {
                current = it->path();
                found = true;
                break;
            }
        }
        if (!found)
            return std::nullopt;
    }
    return current;
}

// Reads the identity from default.bak, else default.xbe, through `open`.
template <class OpenFn>
void identify(GameSource& s, OpenFn&& open) {
    for (const char* name : {"default.bak", "default.xbe"}) {
        std::shared_ptr<const RandomAccessFile> file = open(name);
        if (!file)
            continue;
        s.identityFile = name;
        std::vector<std::byte> head(
            static_cast<std::size_t>(std::min<std::uint64_t>(file->size(), kXbeHeaderRead)));
        head.resize(file->readAt(0, head));
        std::string error;
        s.identity = readXbeIdentity(head, &error);
        if (!s.identity)
            s.identityError = std::move(error);
        return;
    }
}

std::optional<GameSource> probeFolder(const std::filesystem::path& path) {
    GameSource s;
    s.kind = GameSource::Kind::DiscFolder;
    s.path = path;
    identify(s, [&](const char* name) -> std::shared_ptr<const RandomAccessFile> {
        const auto p = findHostPath(path, name);
        std::error_code ec;
        return p && std::filesystem::is_regular_file(*p, ec) ? OsFile::open(*p) : nullptr;
    });
    std::error_code ec;
    for (const std::string& name : requiredDiscFiles()) {
        const auto p = findHostPath(path, name);
        if (!p || !std::filesystem::is_regular_file(*p, ec))
            s.missing.push_back(name);
    }
    return s;
}

std::optional<GameSource> probeImage(const std::filesystem::path& path, std::string* error) {
    std::string imageError;
    auto image = XdvdfsImage::openImage(path, &imageError);
    if (!image) {
        setError(error, std::format("{} is not an Xbox disc image ({})", str::fromPath(path), imageError));
        return std::nullopt;
    }
    GameSource s;
    s.kind = GameSource::Kind::DiscImage;
    s.path = path;
    s.partitionOffset = image->partitionOffset();
    identify(s,
             [&](const char* name) -> std::shared_ptr<const RandomAccessFile> { return image->open(name); });
    for (const std::string& name : requiredDiscFiles())
        if (!image->exists(name))
            s.missing.push_back(name);
    s.files = std::move(image);
    return s;
}

} // namespace

std::string GameSource::describe() const {
    const std::string p = str::fromPath(path);
    std::string out =
        kind == Kind::DiscImage ? std::format("disc image {}", p) : std::format("disc folder {}", p);
    if (identity)
        out += std::format(" ({}, {})", identity->titleName.empty() ? "untitled" : identity->titleName,
                           formatTitleId(identity->titleId));
    return out;
}

std::string GameSource::problem() const {
    if (identityFile.empty())
        return "no default.xbe: not an Xbox game disc";
    if (!identity)
        return std::format("{} cannot be read: {}", identityFile, identityError);
    if (!identified())
        return std::format("this is not MechAssault's disc but {} ({}, title id 0x{:08X})",
                           identity->titleName.empty() ? "another title" : identity->titleName,
                           formatTitleId(identity->titleId), identity->titleId);
    if (!missing.empty())
        return std::format("the disc's files are incomplete (missing {})", joinNames(missing));
    return {};
}

const std::vector<std::string>& requiredDiscFiles() {
    // The archives World::MountCoreArchives (MA 0x000c7710) mounts at boot
    // and the intro caches (local/re/maps/files.md section 7), and the bank
    // of sound effects opened from the disc directly.
    static const std::vector<std::string> files = {"Common.mgf", "text.mgf", "movies.mgf",
                                                   "Audio/SFX.d1Bank"};
    return files;
}

std::optional<GameSource> probeGameSource(const std::filesystem::path& input, std::string* error) {
    std::error_code ec;
    if (input.empty()) {
        setError(error, "no game data location given");
        return std::nullopt;
    }
    std::filesystem::path path = input;
    if (!std::filesystem::exists(path, ec)) {
        setError(error, std::format("{} does not exist", str::fromPath(path)));
        return std::nullopt;
    }
    // Pointing at the disc's executable means its folder.
    if (std::filesystem::is_regular_file(path, ec)) {
        const std::string name = str::fromPath(path.filename());
        if (str::iequals(name, "default.xbe") || str::iequals(name, "default.bak"))
            path = path.parent_path();
    }
    if (std::filesystem::is_directory(path, ec))
        return probeFolder(path);
    return probeImage(path, error);
}

std::shared_ptr<const FileSystem> openGameSource(GameSource& source, std::string* error) {
    if (source.files)
        return source.files;
    if (source.kind == GameSource::Kind::DiscImage) {
        auto image = XdvdfsImage::openImage(source.path, error);
        if (!image)
            return nullptr;
        source.files = std::move(image);
        return source.files;
    }
    std::error_code ec;
    if (!std::filesystem::is_directory(source.path, ec)) {
        setError(error, std::format("{} is not a folder", str::fromPath(source.path)));
        return nullptr;
    }
    source.files = std::make_shared<DirectoryFs>(source.path);
    return source.files;
}

bool mountGameSource(Vfs& vfs, GameSource& source, std::string* error) {
    auto files = openGameSource(source, error);
    if (!files)
        return false;
    vfs.mount(std::move(files));
    return true;
}

const std::vector<std::string>& bootPackagePaths() {
    static const std::vector<std::string> paths = {"D:\\Movies.mgf", "D:\\Text.mgf", "D:\\Common.mgf"};
    return paths;
}

std::vector<std::string> packagePaths(const FileSystem& disc) {
    std::vector<std::string> boot, others;
    for (const std::string& p : bootPackagePaths())
        if (disc.exists(std::string_view(p).substr(3)))
            boot.push_back(p);
    disc.forEachFile([&](const EntryInfo& e) {
        if (e.path.find('/') != std::string::npos || !str::iendsWith(e.path, ".mgf"))
            return;
        const bool isBoot = std::ranges::any_of(bootPackagePaths(), [&](const std::string& p) {
            return str::iequals(std::string_view(p).substr(3), e.path);
        });
        if (!isBoot)
            others.push_back("D:\\" + e.path);
    });
    std::ranges::sort(others);
    boot.insert(boot.end(), others.begin(), others.end());
    return boot;
}

std::unique_ptr<FileManager> mountPackages(GameSource& source, const std::vector<std::string>& packages,
                                           bool keepPaths, std::string* error) {
    const auto files = openGameSource(source, error);
    if (!files)
        return nullptr;
    auto fm = std::make_unique<FileManager>();
    fm->mapDrive('D', files);
    fm->setKeepPaths(keepPaths);
    for (const std::string& p : packages) {
        const std::string path = path::hasDrive(p) ? p : "D:\\" + p;
        if (!fm->addPackage(path, error))
            return nullptr;
    }
    return fm;
}

SourceCheck checkGameSource(const std::filesystem::path& path) {
    SourceCheck r;
    std::string error;
    auto source = probeGameSource(path, &error);
    if (!source) {
        r.message = error;
        return r;
    }
    const std::string shown = str::fromPath(path);
    if (!source->usable()) {
        r.message = std::format("{}: {}", shown, source->problem());
        r.source = std::move(source);
        return r;
    }
    const auto files = openGameSource(*source, &error);
    if (!files) {
        r.message = std::format("{}: {}", shown, error);
        r.source = std::move(source);
        return r;
    }
    // The archives must at least open as the game opens them.
    for (const std::string& name : requiredDiscFiles()) {
        if (!str::iendsWith(name, ".mgf"))
            continue;
        if (!MgfArchive::openArchive(files->open(name), name, &error, false)) {
            r.message = std::format("{}: cannot read {}: {}", shown, name, error);
            r.source = std::move(source);
            return r;
        }
    }
    r.message = std::format("OK: {}", source->describe());
    r.source = std::move(source);
    r.ok = true;
    return r;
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
    auto consider = [&](const std::filesystem::path& p) {
        if (std::ranges::find(found, p) != found.end())
            return;
        if (auto s = probeGameSource(p); s && s->usable())
            found.push_back(p);
    };
    for (const auto& root : roots) {
        if (root.empty() || !std::filesystem::is_directory(root, ec))
            continue;
        consider(root);
        for (std::filesystem::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string ext = str::lower(str::fromPath(it->path().extension()));
            if (it->is_regular_file(ec) && (ext == ".iso" || ext == ".xiso"))
                consider(it->path());
            else if (it->is_directory(ec))
                consider(it->path());
        }
    }
    return found;
}

} // namespace ma::vfs
