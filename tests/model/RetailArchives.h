#pragma once

// The retail .gr2 files, read straight out of the disc's .mgf archives for
// the model's retail-gated tests.
//
// TEMPORARY, test-only: a minimal reader of the archive formats (the packed
// wrapper of zlib blocks and the plain "mgf " archive inside it, from the
// files map) until the vfs module mounts the game data for tests (the
// TODO(vfs) in tests/TestData.h); then this goes and the tests list the
// .gr2 files through the vfs. It reads only what it needs: the table of
// contents and the blocks holding .gr2 files, each distinct file once.

#include "TestData.h"
#include "core/Crc32.h"
#include "core/File.h"
#include "core/StringUtil.h"

#include <miniz.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

// Skips the current test unless the game data are a folder of the disc's
// files: a disc image needs the vfs (as GameData.RetailSourceChecks skips).
#define MA_REQUIRE_GAME_DATA_FOLDER()                                                                        \
    do {                                                                                                     \
        MA_REQUIRE_GAME_DATA();                                                                              \
        if (::ma::test::gameData()->isImage)                                                                 \
            GTEST_SKIP() << "the model's retail tests read a folder of the disc's files; disc images need "  \
                            "the vfs module";                                                                \
    } while (0)

namespace ma::test {

struct RetailFile {
    std::string where; // "<archive>:<path>"
    std::vector<std::byte> bytes;
};

class MgfReader {
public:
    static std::unique_ptr<MgfReader> open(const std::filesystem::path& path, std::string& error) {
        auto r = std::unique_ptr<MgfReader>(new MgfReader);
        r->m_file = OsFile::open(path);
        if (!r->m_file) {
            error = "cannot open";
            return nullptr;
        }
        std::byte head[0x20];
        if (!r->m_file->readExact(0, head)) {
            error = "too short";
            return nullptr;
        }
        if (loadLE<std::uint32_t>(head) == 0x2066676Du) { // "mgf "
            r->m_size = r->m_file->size();
            return r;
        }
        if (loadLE<std::uint32_t>(head + 4) != 0xC5735A0Fu) {
            error = "neither a packed nor a plain archive";
            return nullptr;
        }
        r->m_packed = true;
        const auto count = loadLE<std::uint32_t>(head + 8);
        r->m_size = loadLE<std::uint32_t>(head + 0x0C);
        r->m_blockSize = loadLE<std::uint32_t>(head + 0x14);
        std::vector<std::byte> table(std::size_t{count} * 12);
        if (r->m_blockSize == 0 || !r->m_file->readExact(0x20, table)) {
            error = "bad block table";
            return nullptr;
        }
        for (std::uint32_t i = 0; i < count; ++i)
            r->m_blocks.push_back({loadLE<std::uint32_t>(table.data() + 12 * i),
                                   loadLE<std::uint32_t>(table.data() + 12 * i + 4)});
        return r;
    }

    // Bytes of the plain archive (inflated, for a packed one).
    bool read(std::uint64_t offset, std::span<std::byte> out) {
        if (offset + out.size() > m_size)
            return false;
        if (!m_packed)
            return m_file->readExact(offset, out);
        std::size_t done = 0;
        while (done < out.size()) {
            const std::uint64_t at = offset + done;
            const auto index = static_cast<std::uint32_t>(at / m_blockSize);
            const std::vector<std::byte>* block = this->block(index);
            if (!block)
                return false;
            const std::size_t within = static_cast<std::size_t>(at % m_blockSize);
            if (within >= block->size())
                return false;
            const std::size_t n = std::min(out.size() - done, block->size() - within);
            std::copy_n(block->begin() + static_cast<std::ptrdiff_t>(within), n, out.begin() + done);
            done += n;
        }
        return true;
    }

    struct Entry {
        std::string path;
        std::uint32_t offset;
        std::uint32_t size;
        std::uint32_t crc; // the engine's CRC-32 of the file's bytes
    };

    // The files whose name ends in `extension` (any case), with their paths.
    bool files(std::string_view extension, std::vector<Entry>& out, std::string& error) {
        std::byte h[0x40];
        if (!read(0, h) || loadLE<std::uint32_t>(h) != 0x2066676Du) {
            error = "no mgf header";
            return false;
        }
        const auto fileCount = loadLE<std::uint32_t>(h + 0x0C);
        const auto fileTable = loadLE<std::uint32_t>(h + 0x14);
        const auto nodeCount = loadLE<std::uint32_t>(h + 0x18);
        const auto nodeTable = loadLE<std::uint32_t>(h + 0x20);
        const auto stringBytes = loadLE<std::uint32_t>(h + 0x24);
        const auto stringTable = loadLE<std::uint32_t>(h + 0x28);
        std::vector<std::byte> filesRaw(std::size_t{fileCount} * 28), nodes(std::size_t{nodeCount} * 24),
            strings(stringBytes);
        if (!read(fileTable, filesRaw) || !read(nodeTable, nodes) || !read(stringTable, strings)) {
            error = "table of contents outside the archive";
            return false;
        }
        auto node = [&nodes](std::uint32_t i, std::size_t field) {
            return loadLE<std::int32_t>(nodes.data() + 24 * std::size_t{i} + field);
        };
        auto name = [&](std::uint32_t i) -> std::string {
            const auto off = static_cast<std::uint32_t>(node(i, 0x10));
            if (off == 0 || off >= stringBytes)
                return {};
            const char* s = reinterpret_cast<const char*>(strings.data()) + off;
            return std::string(s, strnlen(s, stringBytes - off));
        };
        for (std::uint32_t i = 0; i < nodeCount; ++i) {
            const std::int32_t fileIndex = node(i, 0x14);
            if (fileIndex < 0 || static_cast<std::uint32_t>(fileIndex) >= fileCount)
                continue;
            const std::string leaf = name(i);
            if (leaf.size() < extension.size() ||
                !str::iequals(std::string_view(leaf).substr(leaf.size() - extension.size()), extension))
                continue;
            std::string path = leaf;
            std::int32_t parent = node(i, 4);
            for (int depth = 0; parent >= 0 && static_cast<std::uint32_t>(parent) < nodeCount && depth < 64;
                 ++depth) {
                const std::string dir = name(static_cast<std::uint32_t>(parent));
                path = (dir == "\\" ? dir : dir + "\\") + path;
                parent = node(static_cast<std::uint32_t>(parent), 4);
            }
            const std::byte* f = filesRaw.data() + 28 * static_cast<std::size_t>(fileIndex);
            out.push_back({path, loadLE<std::uint32_t>(f + 0x18), loadLE<std::uint32_t>(f + 0x14),
                           loadLE<std::uint32_t>(f + 0x0C)});
        }
        return true;
    }

private:
    MgfReader() = default;

    const std::vector<std::byte>* block(std::uint32_t index) {
        if (const auto it = m_cache.find(index); it != m_cache.end())
            return &it->second;
        if (index >= m_blocks.size())
            return nullptr;
        std::vector<std::byte> packed(m_blocks[index][1]);
        if (!m_file->readExact(m_blocks[index][0], packed))
            return nullptr;
        std::vector<std::byte> out(m_blockSize);
        const std::size_t n = tinfl_decompress_mem_to_mem(out.data(), out.size(), packed.data(),
                                                          packed.size(), TINFL_FLAG_PARSE_ZLIB_HEADER);
        if (n == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED)
            return nullptr;
        out.resize(n);
        return &m_cache.emplace(index, std::move(out)).first->second;
    }

    std::unique_ptr<OsFile> m_file;
    bool m_packed = false;
    std::uint64_t m_size = 0;
    std::uint32_t m_blockSize = 0;
    std::vector<std::array<std::uint32_t, 2>> m_blocks;
    std::map<std::uint32_t, std::vector<std::byte>> m_cache;
};

// Every distinct .gr2 file of every archive in the game data folder (the
// same bytes under several names or in several archives count once, by
// their size and the archive's CRC of them, which is checked). Empty, with
// `error` set, when the game data are a disc image or an archive cannot be
// read.
inline std::vector<RetailFile> distinctRetailFiles(std::string_view extension, std::string& error) {
    std::vector<RetailFile> out;
    const GameDataLocation* data = gameData();
    if (!data || data->isImage) {
        error = "the game data are not a folder of the disc's files";
        return out;
    }
    std::vector<std::filesystem::path> archives;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(data->path, ec))
        if (e.is_regular_file(ec) && str::iequals(str::fromPath(e.path().extension()), ".mgf"))
            archives.push_back(e.path());
    std::ranges::sort(archives);
    std::set<std::pair<std::uint32_t, std::uint32_t>> seen;
    for (const auto& path : archives) {
        const std::string archive = str::fromPath(path.filename());
        auto reader = MgfReader::open(path, error);
        std::vector<MgfReader::Entry> entries;
        if (!reader || !reader->files(extension, entries, error)) {
            error = archive + ": " + error;
            return {};
        }
        for (const auto& entry : entries) {
            if (!seen.insert({entry.size, entry.crc}).second)
                continue;
            RetailFile f{archive + ":" + entry.path, std::vector<std::byte>(entry.size)};
            if (!reader->read(entry.offset, f.bytes) || crc32::update(f.bytes) != entry.crc) {
                error = f.where + ": unreadable or its CRC does not match";
                return {};
            }
            out.push_back(std::move(f));
        }
    }
    return out;
}

} // namespace ma::test
