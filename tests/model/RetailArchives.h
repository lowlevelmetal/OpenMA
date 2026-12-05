#pragma once

// The retail .gr2 files for the model's retail-gated tests, read out of the
// disc's .mgf archives through the vfs module (the game source
// OPENMA_GAME_DATA names: the disc image or a folder of its files).

#include "TestData.h"
#include "core/Crc32.h"
#include "core/StringUtil.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ma::test {

struct RetailFile {
    std::string where; // "<archive>:<path>"
    std::vector<std::byte> bytes;
};

// Every distinct file ending in `extension` of every archive at the root of
// the disc, archives in name order without regard to case (the same bytes
// under several names or in several archives count once, by their size and
// the archive's CRC of them, which is checked). Empty, with `error` set,
// without game data or when an archive or a file cannot be read.
inline std::vector<RetailFile> distinctRetailFiles(std::string_view extension, std::string& error) {
    std::vector<RetailFile> out;
    const vfs::GameSource* source = gameSource();
    if (!gameData() || !source || !source->files) {
        error = "no game data";
        return out;
    }
    std::vector<std::string> archives;
    for (const std::string& p : vfs::packagePaths(*source->files))
        archives.push_back(p.substr(3)); // without "D:\"
    std::ranges::sort(
        archives, [](const std::string& a, const std::string& b) { return str::lower(a) < str::lower(b); });
    std::set<std::pair<std::uint32_t, std::uint32_t>> seen;
    for (const std::string& name : archives) {
        const auto archive = gameArchive(name);
        if (!archive) {
            error = name + ": does not open";
            return {};
        }
        for (std::size_t i = 0; i < archive->entries().size(); ++i) {
            const auto& entry = archive->entries()[i];
            const std::string path = archive->entryPath(i);
            if (!str::iendsWith(path, extension) || !seen.insert({entry.size, entry.crc}).second)
                continue;
            RetailFile f{name + ":" + path, {}};
            const auto file = archive->openEntry(entry);
            if (file)
                f.bytes = file->readAll();
            if (!file || f.bytes.size() != entry.size || crc32::update(f.bytes) != entry.crc) {
                error = f.where + ": unreadable or its CRC does not match";
                return {};
            }
            out.push_back(std::move(f));
        }
    }
    return out;
}

} // namespace ma::test
