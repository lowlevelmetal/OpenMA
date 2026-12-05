// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "vfs/DirectoryFs.h"

#include "core/Log.h"
#include "core/StringUtil.h"

#include <algorithm>
#include <chrono>
#include <vector>

namespace ma::vfs {

DirectoryFs::DirectoryFs(std::filesystem::path root, int maxDepth)
    : m_root(std::move(root)), m_maxDepth(maxDepth) {
    rescan();
}

void DirectoryFs::rescan() {
    m_entries.clear();
    std::error_code ec;
    if (!std::filesystem::is_directory(m_root, ec)) {
        log::warn("vfs: '{}' is not a folder", str::fromPath(m_root));
        return;
    }
    m_entries.emplace("", Entry{m_root, 0, true});
    scan(m_root, "", 0);
}

void DirectoryFs::scan(const std::filesystem::path& dir, const std::string& prefix, int depth) {
    std::error_code ec;
    std::vector<std::filesystem::directory_entry> children;
    for (std::filesystem::directory_iterator
             it(dir, std::filesystem::directory_options::skip_permission_denied, ec),
         end;
         !ec && it != end; it.increment(ec))
        children.push_back(*it);
    // A fixed order, so which of two names differing only in case wins does
    // not depend on the host's listing order.
    std::ranges::sort(children, {}, [](const auto& e) { return e.path().filename(); });
    for (const auto& child : children) {
        const std::string name = str::fromPath(child.path().filename());
        const std::string key = prefix.empty() ? str::lower(name) : prefix + "/" + str::lower(name);
        if (child.is_directory(ec)) {
            if (!m_entries.try_emplace(key, Entry{child.path(), 0, true}).second) {
                log::debug("vfs: '{}' hidden by a name differing only in case", str::fromPath(child.path()));
                continue;
            }
            if (depth + 1 < m_maxDepth)
                scan(child.path(), key, depth + 1);
        } else if (child.is_regular_file(ec)) {
            const auto size = child.file_size(ec);
            if (!m_entries.try_emplace(key, Entry{child.path(), ec ? 0 : size, false}).second)
                log::debug("vfs: '{}' hidden by a name differing only in case", str::fromPath(child.path()));
        }
    }
}

std::string DirectoryFs::describe() const {
    return "folder " + str::fromPath(m_root);
}

std::optional<std::filesystem::path> DirectoryFs::hostPath(std::string_view path) const {
    const auto it = m_entries.find(str::normalizeVirtualPath(path));
    if (it == m_entries.end())
        return std::nullopt;
    return it->second.hostPath;
}

std::shared_ptr<RandomAccessFile> DirectoryFs::open(std::string_view path) const {
    const auto it = m_entries.find(str::normalizeVirtualPath(path));
    if (it == m_entries.end() || it->second.isDirectory)
        return nullptr;
    return OsFile::open(it->second.hostPath);
}

bool DirectoryFs::exists(std::string_view path) const {
    const auto it = m_entries.find(str::normalizeVirtualPath(path));
    return it != m_entries.end() && !it->second.isDirectory;
}

std::optional<EntryInfo> DirectoryFs::stat(std::string_view path) const {
    const std::string key = str::normalizeVirtualPath(path);
    const auto it = m_entries.find(key);
    if (it == m_entries.end())
        return std::nullopt;
    EntryInfo info{key, it->second.size, it->second.isDirectory, 0};
    std::error_code ec;
    const auto written = std::filesystem::last_write_time(it->second.hostPath, ec);
    if (!ec) {
        const auto sys = std::chrono::file_clock::to_sys(written);
        info.mtime = std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
    }
    return info;
}

void DirectoryFs::forEachFile(const std::function<void(const EntryInfo&)>& fn) const {
    for (const auto& [key, e] : m_entries)
        if (!e.isDirectory)
            fn(EntryInfo{key, e.size, false, 0});
}

} // namespace ma::vfs
