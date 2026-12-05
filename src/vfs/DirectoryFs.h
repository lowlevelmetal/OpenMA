// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "vfs/FileSystem.h"

#include <filesystem>
#include <optional>
#include <unordered_map>

namespace ma::vfs {

// A host folder exposed with case-insensitive lookups, also on hosts whose
// file system is case-sensitive: the tree is indexed once at construction
// under lower-case keys (call rescan() if files are added later). On such a
// host two names that differ only in case cannot both be reached; the first
// in the folder's sorted listing is kept.
class DirectoryFs final : public FileSystem {
public:
    explicit DirectoryFs(std::filesystem::path root, int maxDepth = 16);

    const std::filesystem::path& root() const { return m_root; }
    void rescan();

    std::string describe() const override;
    std::shared_ptr<RandomAccessFile> open(std::string_view path) const override;
    bool exists(std::string_view path) const override;
    std::optional<EntryInfo> stat(std::string_view path) const override;
    void forEachFile(const std::function<void(const EntryInfo&)>& fn) const override;

    // Host path for a virtual path, if the file or directory exists.
    std::optional<std::filesystem::path> hostPath(std::string_view path) const;

private:
    struct Entry {
        std::filesystem::path hostPath;
        std::uint64_t size;
        bool isDirectory;
    };
    void scan(const std::filesystem::path& dir, const std::string& prefix, int depth);

    std::filesystem::path m_root;
    int m_maxDepth;
    std::unordered_map<std::string, Entry> m_entries; // files and directories, by lower-case path
};

} // namespace ma::vfs
