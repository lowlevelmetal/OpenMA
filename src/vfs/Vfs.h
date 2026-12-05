// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "vfs/FileSystem.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ma::vfs {

// Ordered stack of mounted file systems, itself a file system. When several
// provide the same path, the mount with the highest priority wins; among
// equal priorities the most recently mounted wins.
//
// This is OpenMA's own view of the game data (the disc's files, tools'
// listings). The game's view of its packages is vfs::FileManager, which
// follows the original's rules (hash-only lookup, newest mtime wins).
class Vfs final : public FileSystem {
public:
    void mount(std::shared_ptr<const FileSystem> fs, int priority = 0);
    void clear();
    std::size_t mountCount() const { return m_mounts.size(); }

    std::string describe() const override;
    std::shared_ptr<RandomAccessFile> open(std::string_view path) const override;
    bool exists(std::string_view path) const override;
    std::optional<EntryInfo> stat(std::string_view path) const override;
    // Every file once, from its winning mount.
    void forEachFile(const std::function<void(const EntryInfo&)>& fn) const override;

    std::optional<std::vector<std::byte>> readAll(std::string_view path) const;

    // The file system that would satisfy open(path), or nullptr.
    const FileSystem* resolve(std::string_view path) const;

    // Union of all files, each path reported once (from its winning mount),
    // sorted by path.
    std::vector<EntryInfo> listFiles() const;

private:
    struct Mount {
        std::shared_ptr<const FileSystem> fs;
        int priority;
        std::uint64_t order;
    };
    std::vector<Mount> m_mounts; // sorted: highest precedence first
    std::uint64_t m_nextOrder = 0;
};

} // namespace ma::vfs
