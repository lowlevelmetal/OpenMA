#pragma once

// The retail files the fmt tests read: the members of the disc's .mgf
// archives, read through the vfs module from the game source
// OPENMA_GAME_DATA names (the disc image or a folder of its files). Tests
// skip without one (MA_REQUIRE_GAME_DATA).

#include "TestData.h"
#include "core/StringUtil.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ma::test {

struct RetailFile {
    std::string archive; // "Common.mgf" (the disc lists most names in lower case)
    std::string path;    // as the archive lists it: "\Fonts\English\ArialReg20.mgFont"
    std::uint32_t crc = 0;
    std::uint64_t size = 0;
    std::shared_ptr<const vfs::MgfArchive> source;
    std::size_t entry = 0; // in source->entries()
};

inline std::vector<std::byte> readRetailFile(const RetailFile& f) {
    if (!f.source || f.entry >= f.source->entries().size())
        return {};
    const auto file = f.source->openEntry(f.source->entries()[f.entry]);
    return file ? file->readAll() : std::vector<std::byte>{};
}

// The key an archive path is looked up by: lower case, '\' separators, no
// leading separator ("\Models\X.node" and "models/x.NODE" meet).
inline std::string manifestKey(std::string_view path) {
    std::string key = str::lower(path);
    std::ranges::replace(key, '/', '\\');
    while (!key.empty() && key.front() == '\\')
        key.erase(key.begin());
    return key;
}

// Every member of one archive, by manifestKey.
struct ArchiveIndex {
    std::string archive; // "mission01.mgf"
    std::vector<RetailFile> members;
    std::unordered_map<std::string, std::size_t> byKey;

    const RetailFile* find(std::string_view path) const {
        const auto it = byKey.find(manifestKey(path));
        return it == byKey.end() ? nullptr : &members[it->second];
    }
};

// Every archive at the root of the disc, ordered by name without regard to
// case, its members in file table order (empty without game data).
inline const std::vector<ArchiveIndex>& archiveIndexes() {
    static const std::vector<ArchiveIndex> all = [] {
        std::vector<ArchiveIndex> out;
        const vfs::GameSource* source = gameSource();
        if (!gameData() || !source || !source->files)
            return out;
        std::vector<std::string> names;
        for (const std::string& p : vfs::packagePaths(*source->files))
            names.push_back(p.substr(3)); // "D:\"
        std::ranges::sort(
            names, [](const std::string& a, const std::string& b) { return str::lower(a) < str::lower(b); });
        for (const std::string& name : names) {
            const auto archive = gameArchive(name);
            if (!archive) {
                ADD_FAILURE() << name << " does not open";
                continue;
            }
            ArchiveIndex index;
            index.archive = name;
            for (std::size_t i = 0; i < archive->entries().size(); ++i) {
                const auto& e = archive->entries()[i];
                RetailFile f{name, archive->entryPath(i), e.crc, e.size, archive, i};
                index.byKey.emplace(manifestKey(f.path), index.members.size());
                index.members.push_back(std::move(f));
            }
            out.push_back(std::move(index));
        }
        return out;
    }();
    return all;
}

// One file per distinct content (CRC and size) among the members whose names
// end with one of `extensions` (".tif", any case), the first in archive-name
// and file table order.
inline std::vector<RetailFile> distinctRetailFiles(std::initializer_list<std::string_view> extensions) {
    std::vector<RetailFile> out;
    std::set<std::pair<std::uint32_t, std::uint64_t>> seen;
    for (const auto& archive : archiveIndexes()) {
        for (const auto& f : archive.members) {
            if (std::ranges::none_of(extensions,
                                     [&](std::string_view ext) { return str::iendsWith(f.path, ext); }))
                continue;
            if (seen.emplace(f.crc, f.size).second)
                out.push_back(f);
        }
    }
    return out;
}

// The archive called `name` ("Common.mgf"), or null.
inline const ArchiveIndex* archiveIndex(std::string_view name) {
    for (const auto& a : archiveIndexes())
        if (str::iequals(a.archive, name))
            return &a;
    return nullptr;
}

} // namespace ma::test
