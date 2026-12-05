// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "core/File.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace ma::vfs {

struct EntryInfo {
    std::string path; // normalized virtual path (see str::normalizeVirtualPath)
    std::uint64_t size = 0;
    bool isDirectory = false;
    // Last write time in Unix seconds (UTC), 0 when the source has none.
    std::int64_t mtime = 0;
};

// A read-only tree of files addressed by normalized virtual paths
// (lowercase, '/' separated, no leading slash; "" is the root). Lookups are
// case-insensitive, as the Xbox's file systems match names.
class FileSystem {
public:
    virtual ~FileSystem() = default;

    // Human-readable description for logs and the setup UI.
    virtual std::string describe() const = 0;

    virtual std::shared_ptr<RandomAccessFile> open(std::string_view path) const = 0;
    // True for a file (not a directory).
    virtual bool exists(std::string_view path) const = 0;
    // A file or a directory ("" is the root), or std::nullopt.
    virtual std::optional<EntryInfo> stat(std::string_view path) const = 0;

    // Calls `fn` for every file (not directory) in the tree.
    virtual void forEachFile(const std::function<void(const EntryInfo&)>& fn) const = 0;
};

} // namespace ma::vfs
