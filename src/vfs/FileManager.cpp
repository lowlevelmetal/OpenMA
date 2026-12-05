#include "vfs/FileManager.h"

#include "core/Crc32.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "vfs/MgfArchive.h"
#include "vfs/StreamIO.h"

#include <chrono>
#include <format>

namespace ma::vfs {
namespace {

void setError(std::string* error, std::string msg) {
    if (error)
        *error = std::move(msg);
}

int driveIndex(char letter) {
    const char c = str::toUpper(letter);
    return c >= 'A' && c <= 'Z' ? c - 'A' : -1;
}

// The host path of `rest` (a drive path without its "X:") under `folder`,
// each name matched without regard to case. With `create`, the last name
// may be missing (it is then used as given). ".." is refused, so a path
// never leaves the drive's folder.
std::optional<std::filesystem::path> resolveHostPath(const std::filesystem::path& folder,
                                                     std::string_view rest, bool create) {
    std::vector<std::string_view> names;
    const std::string fixed = path::fixSlashes(rest);
    for (std::string_view part : str::split(fixed, '\\')) {
        if (part.empty() || part == ".")
            continue;
        if (part == "..")
            return std::nullopt;
        names.push_back(part);
    }
    std::filesystem::path current = folder;
    std::error_code ec;
    for (std::size_t i = 0; i < names.size(); ++i) {
        const bool last = i + 1 == names.size();
        const std::filesystem::path exact = current / str::toPath(names[i]);
        if (std::filesystem::exists(exact, ec)) {
            current = exact;
            continue;
        }
        bool found = false;
        for (std::filesystem::directory_iterator it(current, ec), end; !ec && it != end; it.increment(ec)) {
            if (str::iequals(str::fromPath(it->path().filename()), names[i])) {
                current = it->path();
                found = true;
                break;
            }
        }
        if (found)
            continue;
        if (create && last)
            return exact;
        return std::nullopt;
    }
    return current;
}

} // namespace

FileManager::FileManager() {
    // MA 0x00021040: the root directory is the current one at construction;
    // MA 0x000267a0 FileManager::Create then pushes "\" (string at 0x002e863c).
    m_rootDir = m_cwd.get();
    m_cwd.push("\\");
}

FileManager::~FileManager() = default;

void FileManager::mapDrive(char letter, std::shared_ptr<const FileSystem> fs) {
    if (const int i = driveIndex(letter); i >= 0)
        m_drives[static_cast<std::size_t>(i)] = Drive{std::move(fs), std::nullopt};
}

void FileManager::mapHostDrive(char letter, std::filesystem::path folder) {
    if (const int i = driveIndex(letter); i >= 0)
        m_drives[static_cast<std::size_t>(i)] = Drive{nullptr, HostDrive{std::move(folder)}};
}

void FileManager::unmapDrive(char letter) {
    if (const int i = driveIndex(letter); i >= 0)
        m_drives[static_cast<std::size_t>(i)] = Drive{};
}

const FileManager::Drive* FileManager::driveFor(std::string_view path, std::string_view* rest) const {
    if (!path::hasDrive(path))
        return nullptr;
    const Drive& d = m_drives[static_cast<std::size_t>(driveIndex(path[0]))];
    if (!d.fs && !d.host)
        return nullptr;
    *rest = path.substr(2);
    return &d;
}

std::shared_ptr<RandomAccessFile> FileManager::openDriveFile(std::string_view path) const {
    std::string_view rest;
    const Drive* d = driveFor(path, &rest);
    if (!d)
        return nullptr;
    if (d->host) {
        const auto host = resolveHostPath(d->host->folder, rest, false);
        std::error_code ec;
        if (!host || !std::filesystem::is_regular_file(*host, ec))
            return nullptr;
        return OsFile::open(*host);
    }
    return d->fs->open(str::normalizeVirtualPath(rest));
}

std::optional<EntryInfo> FileManager::statDriveFile(std::string_view path) const {
    std::string_view rest;
    const Drive* d = driveFor(path, &rest);
    if (!d)
        return std::nullopt;
    if (d->host) {
        const auto host = resolveHostPath(d->host->folder, rest, false);
        if (!host)
            return std::nullopt;
        std::error_code ec;
        EntryInfo info;
        info.path = str::normalizeVirtualPath(rest);
        info.isDirectory = std::filesystem::is_directory(*host, ec);
        info.size = info.isDirectory ? 0 : std::filesystem::file_size(*host, ec);
        if (const auto t = std::filesystem::last_write_time(*host, ec); !ec)
            info.mtime = std::chrono::duration_cast<std::chrono::seconds>(
                             std::chrono::file_clock::to_sys(t).time_since_epoch())
                             .count();
        return info;
    }
    return d->fs->stat(str::normalizeVirtualPath(rest));
}

std::optional<std::filesystem::path> FileManager::hostPathForWrite(std::string_view path) const {
    std::string_view rest;
    const Drive* d = driveFor(path, &rest);
    if (!d || !d->host)
        return std::nullopt;
    return resolveHostPath(d->host->folder, rest, true);
}

bool FileManager::addPackage(std::string_view path, std::string* error) {
    // MA 0x00020f10: the archive is opened raw (read, no package lookup).
    StreamIO stream;
    if (!stream.open(this, path, StreamIO::kRead | StreamIO::kRaw)) {
        setError(error, std::format("cannot open '{}' (error 0x{:08X})", path, stream.lastError()));
        return false;
    }
    std::string archiveError;
    auto archive = MgfArchive::openArchive(stream.file(), stream.name(), &archiveError, m_keepPaths);
    if (!archive) {
        setError(error, archiveError);
        return false;
    }
    // MA 0x00020970 FileManager::LoadMgfDirectory: every entry in table
    // order. A new hash is added; a known one is replaced only when the new
    // entry is strictly newer (equal or older keeps the first registration).
    const auto package = static_cast<std::uint32_t>(m_packages.size());
    const auto& entries = archive->entries();
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const MgfArchive::FileEntry& e = entries[i];
        Record r{package, e.mtime, e.crc, e.hash, e.size, e.offset, {}};
        if (m_keepPaths)
            r.path = archive->entryPath(i);
        if (Record* existing = findFileByHash(e.hash)) {
            if (existing->mtime < e.mtime)
                *existing = std::move(r);
            continue;
        }
        m_byHash.emplace(e.hash, m_records.size());
        m_records.push_back(std::move(r));
    }
    m_sharedCount += archive->header().sharedCount;
    log::info("vfs: mounted {} ({} files)", stream.name(), entries.size());
    m_packages.push_back(Package{stream.name(), std::move(archive)});
    return true;
}

void FileManager::unmountAll() {
    m_packages.clear();
    m_records.clear();
    m_byHash.clear();
    m_sharedCount = 0;
}

const FileManager::Record* FileManager::findFile(std::string_view absolutePath) const {
    return findFileByHash(crc32::hashStringNoCase(absolutePath));
}

const FileManager::Record* FileManager::findFileByHash(std::uint32_t hash) const {
    const auto it = m_byHash.find(hash);
    return it == m_byHash.end() ? nullptr : &m_records[it->second];
}

FileManager::Record* FileManager::findFileByHash(std::uint32_t hash) {
    const auto it = m_byHash.find(hash);
    return it == m_byHash.end() ? nullptr : &m_records[it->second];
}

void FileManager::setPackagesEnabled(bool enabled) {
    if (!enabled) {
        m_cwd.push(m_rootDir);
        m_packagesEnabled = false;
        return;
    }
    m_cwd.pop();
    m_packagesEnabled = true;
}

bool FileManager::exists(std::string_view path) const {
    if (path.empty())
        return false;
    const std::string absolute = m_cwd.makeAbsolute(path);
    if (m_packagesEnabled && !path::hasDrive(absolute))
        return findFile(absolute) != nullptr;
    return statDriveFile(absolute).has_value();
}

std::uint32_t FileManager::getTime(std::string_view path) const {
    if (path.empty())
        return 0;
    const std::string absolute = m_cwd.makeAbsolute(path);
    if (m_packagesEnabled) {
        const Record* r = findFile(absolute);
        return r ? r->mtime : 0;
    }
    // OpenMA: the drive's time in UTC; the original converts to the
    // console's local time (FileTimeToLocalFileTime).
    const auto info = statDriveFile(absolute);
    return info && info->mtime > 0 ? static_cast<std::uint32_t>(info->mtime) : 0;
}

std::shared_ptr<RandomAccessFile> FileManager::openRecord(const Record& record) const {
    if (record.package >= m_packages.size())
        return nullptr;
    const auto& data = m_packages[record.package].archive->data();
    if (std::uint64_t(record.offset) + record.size > data->size())
        return nullptr;
    return std::make_shared<SubFile>(data, record.offset, record.size);
}

} // namespace ma::vfs
