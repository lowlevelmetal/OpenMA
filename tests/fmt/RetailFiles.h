#pragma once

// The retail files the fmt tests read: the disc's .mgf archives unpacked by
// local/work/scripts/mgf_extract.py, one folder <Archive>.mgf per archive
// holding the members and a _manifest.tsv (index, path, size, offset, crc,
// hash, mtime, sharedWith). The folder is $OPENMA_EXTRACT_DIR, or, when only
// $OPENMA_GAME_DATA is set, the work/extract folder beside it (the layout of
// the repository's local/ folder: local/disc and local/work/extract). Tests
// skip when there is none.
//
// TODO(vfs): read the members straight from the archives through the vfs
// module once it lands, keeping the "every distinct file" walks.

#include "core/File.h"
#include "core/StringUtil.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ma::test {

inline std::filesystem::path extractDir() {
    static const std::filesystem::path dir = [] {
        std::error_code ec;
        if (const char* env = std::getenv("OPENMA_EXTRACT_DIR"); env && *env) {
            std::filesystem::path p = str::toPath(env);
            return std::filesystem::is_directory(p, ec) ? p : std::filesystem::path{};
        }
        if (const char* env = std::getenv("OPENMA_GAME_DATA"); env && *env) {
            std::filesystem::path data = str::toPath(env);
            std::filesystem::path p = data.parent_path() / "work" / "extract";
            if (std::filesystem::is_directory(data, ec) && std::filesystem::is_directory(p, ec))
                return p;
        }
        return std::filesystem::path{};
    }();
    return dir;
}

struct RetailFile {
    std::string archive; // "Common.mgf"
    std::string path;    // as the archive lists it: "\Fonts\English\ArialReg20.mgFont"
    std::filesystem::path file;
    std::uint32_t crc = 0;
    std::uint64_t size = 0;
};

// One file per distinct content (CRC and size) among the members whose names
// end with one of `extensions` (".tif", any case), the first in archive-name
// and manifest order.
inline std::vector<RetailFile> distinctRetailFiles(std::initializer_list<std::string_view> extensions) {
    std::vector<RetailFile> out;
    const std::filesystem::path root = extractDir();
    if (root.empty())
        return out;
    std::vector<std::filesystem::path> archives;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(root, ec)) {
        const std::string name = str::fromPath(e.path().filename());
        if (e.is_directory(ec) && str::iendsWith(name, ".mgf") &&
            std::filesystem::is_regular_file(e.path() / "_manifest.tsv", ec))
            archives.push_back(e.path());
    }
    std::ranges::sort(archives);
    std::set<std::pair<std::uint32_t, std::uint64_t>> seen;
    for (const auto& archive : archives) {
        std::ifstream in(archive / "_manifest.tsv", std::ios::binary);
        std::string line;
        std::getline(in, line); // the column names
        while (std::getline(in, line)) {
            // index, path, size, offset, crc, ...
            std::string_view rest = line;
            std::string_view cols[5];
            bool complete = true;
            for (auto& col : cols) {
                const auto tab = rest.find('\t');
                if (tab == std::string_view::npos) {
                    complete = false;
                    break;
                }
                col = rest.substr(0, tab);
                rest.remove_prefix(tab + 1);
            }
            if (!complete)
                continue;
            const std::string_view path = cols[1];
            if (std::ranges::none_of(extensions,
                                     [&](std::string_view ext) { return str::iendsWith(path, ext); }))
                continue;
            RetailFile f;
            f.archive = str::fromPath(archive.filename());
            f.path = std::string(path);
            std::from_chars(cols[2].data(), cols[2].data() + cols[2].size(), f.size);
            std::from_chars(cols[4].data(), cols[4].data() + cols[4].size(), f.crc, 16);
            if (!seen.emplace(f.crc, f.size).second)
                continue;
            std::string rel = f.path;
            std::ranges::replace(rel, '\\', '/');
            while (!rel.empty() && rel.front() == '/')
                rel.erase(rel.begin());
            f.file = archive / str::toPath(rel);
            out.push_back(std::move(f));
        }
    }
    return out;
}

inline std::vector<std::byte> readRetailFile(const RetailFile& f) {
    const auto file = OsFile::open(f.file);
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

// Every member of one unpacked archive, by manifestKey.
struct ArchiveIndex {
    std::string archive; // "Mission01.mgf"
    std::filesystem::path dir;
    std::vector<RetailFile> members;
    std::unordered_map<std::string, std::size_t> byKey;

    const RetailFile* find(std::string_view path) const {
        const auto it = byKey.find(manifestKey(path));
        return it == byKey.end() ? nullptr : &members[it->second];
    }
};

// All unpacked archives, in archive-name order (empty without the folder).
inline const std::vector<ArchiveIndex>& archiveIndexes() {
    static const std::vector<ArchiveIndex> all = [] {
        std::vector<ArchiveIndex> out;
        const std::filesystem::path root = extractDir();
        if (root.empty())
            return out;
        std::vector<std::filesystem::path> archives;
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(root, ec)) {
            const std::string name = str::fromPath(e.path().filename());
            if (e.is_directory(ec) && str::iendsWith(name, ".mgf") &&
                std::filesystem::is_regular_file(e.path() / "_manifest.tsv", ec))
                archives.push_back(e.path());
        }
        std::ranges::sort(archives);
        for (const auto& archive : archives) {
            ArchiveIndex index;
            index.archive = str::fromPath(archive.filename());
            index.dir = archive;
            std::ifstream in(archive / "_manifest.tsv", std::ios::binary);
            std::string line;
            std::getline(in, line);
            while (std::getline(in, line)) {
                std::string_view rest = line;
                std::string_view cols[5];
                bool complete = true;
                for (auto& col : cols) {
                    const auto tab = rest.find('\t');
                    if (tab == std::string_view::npos) {
                        complete = false;
                        break;
                    }
                    col = rest.substr(0, tab);
                    rest.remove_prefix(tab + 1);
                }
                if (!complete)
                    continue;
                RetailFile f;
                f.archive = index.archive;
                f.path = std::string(cols[1]);
                std::from_chars(cols[2].data(), cols[2].data() + cols[2].size(), f.size);
                std::from_chars(cols[4].data(), cols[4].data() + cols[4].size(), f.crc, 16);
                std::string rel = f.path;
                std::ranges::replace(rel, '\\', '/');
                while (!rel.empty() && rel.front() == '/')
                    rel.erase(rel.begin());
                f.file = archive / str::toPath(rel);
                index.byKey.emplace(manifestKey(f.path), index.members.size());
                index.members.push_back(std::move(f));
            }
            out.push_back(std::move(index));
        }
        return out;
    }();
    return all;
}

// The archive called `name` ("Common.mgf"), or null.
inline const ArchiveIndex* archiveIndex(std::string_view name) {
    for (const auto& a : archiveIndexes())
        if (str::iequals(a.archive, name))
            return &a;
    return nullptr;
}

} // namespace ma::test

// Skips the current test when the unpacked archives are not available.
#define MA_REQUIRE_EXTRACT_DIR()                                                                             \
    do {                                                                                                     \
        if (::ma::test::extractDir().empty())                                                                \
            GTEST_SKIP() << "set OPENMA_EXTRACT_DIR (or OPENMA_GAME_DATA beside local/work/extract) to the " \
                            "unpacked archives";                                                             \
    } while (0)
