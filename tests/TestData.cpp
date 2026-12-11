// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "TestData.h"

#include "core/Crc32.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "vfs/MgfArchive.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <system_error>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace ma::test {
namespace {

struct Retail {
    std::optional<vfs::GameSource> source;
    std::unique_ptr<vfs::Vfs> files;
};

const Retail& retail() {
    static const Retail instance = [] {
        Retail r;
        const char* env = std::getenv("OPENMA_GAME_DATA");
        if (!env || !*env)
            return r;
        auto check = vfs::checkGameSource(str::toPath(env));
        if (!check.ok) {
            log::error("OPENMA_GAME_DATA: {}", check.message);
            return r;
        }
        r.source = std::move(check.source);
        r.files = std::make_unique<vfs::Vfs>();
        r.files->mount(r.source->files);
        return r;
    }();
    return instance;
}

void putU16(std::vector<std::byte>& out, std::size_t at, std::uint16_t v) {
    for (int i = 0; i < 2; ++i)
        out[at + i] = std::byte(v >> (8 * i));
}

void putU32(std::vector<std::byte>& out, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out[at + i] = std::byte(v >> (8 * i));
}

std::size_t alignUp(std::size_t v, std::size_t a) {
    return a ? (v + a - 1) / a * a : v;
}

} // namespace

const vfs::Vfs* gameData() {
    return retail().files.get();
}

const vfs::GameSource* gameSource() {
    return retail().source ? &*retail().source : nullptr;
}

std::shared_ptr<const vfs::MgfArchive> gameArchive(std::string_view name) {
    static std::mutex mutex;
    static std::map<std::string, std::shared_ptr<const vfs::MgfArchive>> archives;
    const vfs::Vfs* files = gameData();
    if (!files)
        return nullptr;
    const std::lock_guard lock(mutex);
    const std::string key = str::lower(name);
    if (const auto it = archives.find(key); it != archives.end())
        return it->second;
    std::string error;
    auto archive = vfs::MgfArchive::openArchive(files->open(name), std::string(name), &error);
    if (!archive)
        log::error("game data: {}", error);
    archives.emplace(key, archive);
    return archive;
}

TempDir::TempDir(std::string_view tag) {
#ifdef _WIN32
    const auto pid = static_cast<unsigned long>(_getpid());
#else
    const auto pid = static_cast<unsigned long>(getpid());
#endif
    std::string test = "test";
    if (const auto* info = ::testing::UnitTest::GetInstance()->current_test_info())
        test = std::format("{}_{}", info->test_suite_name(), info->name());
    for (char& c : test) // parameterised tests' names hold '/'
        if (!std::isalnum(static_cast<unsigned char>(c)))
            c = '_';
    m_path = std::filesystem::temp_directory_path() / std::format("openma_{}_{}_{}", tag, test, pid);
    std::error_code ec;
    std::filesystem::remove_all(m_path, ec);
    std::filesystem::create_directories(m_path);
}

TempDir::~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(m_path, ec);
}

std::vector<std::byte> bytesOf(std::string_view text) {
    const auto b = std::as_bytes(std::span(text.data(), text.size()));
    return {b.begin(), b.end()};
}

void writeFile(const std::filesystem::path& path, std::span<const std::byte> data) {
    std::error_code ec;
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
}

std::vector<std::byte> zlibStored(std::span<const std::byte> data) {
    std::vector<std::byte> out{std::byte{0x78}, std::byte{0x01}};
    std::size_t at = 0;
    do {
        const std::size_t n = std::min<std::size_t>(data.size() - at, 0xFFFF);
        const bool last = at + n == data.size();
        out.push_back(std::byte{last ? std::uint8_t(1) : std::uint8_t(0)});
        out.push_back(std::byte(n & 0xFF));
        out.push_back(std::byte(n >> 8));
        out.push_back(std::byte(~n & 0xFF));
        out.push_back(std::byte((~n >> 8) & 0xFF));
        out.insert(out.end(), data.begin() + static_cast<std::ptrdiff_t>(at),
                   data.begin() + static_cast<std::ptrdiff_t>(at + n));
        at += n;
    } while (at < data.size());
    std::uint32_t a = 1, b = 0;
    for (std::byte c : data) {
        a = (a + std::to_integer<std::uint32_t>(c)) % 65521;
        b = (b + a) % 65521;
    }
    const std::uint32_t adler = (b << 16) | a;
    for (int i = 3; i >= 0; --i)
        out.push_back(std::byte(adler >> (8 * i)));
    return out;
}

std::vector<std::byte> makeMgfArchive(const std::vector<MgfFile>& files, std::uint32_t dataAlign) {
    struct Node {
        std::uint32_t dirHash = 0;
        std::int32_t parent = -1, firstChild = -1, nextSibling = -1;
        std::uint32_t nameOffset = 0;
        std::int32_t fileIndex = -1;
    };
    std::vector<Node> nodes;
    std::string strings("MGI\0", 4);
    auto addNode = [&](std::int32_t parent, std::string_view name, const std::string& path,
                       std::int32_t file) {
        strings.resize(alignUp(strings.size(), 4), '\0');
        Node n;
        n.nameOffset = static_cast<std::uint32_t>(strings.size());
        strings.append(name);
        strings.push_back('\0');
        n.parent = parent;
        n.fileIndex = file;
        n.dirHash = file < 0 ? crc32::hashStringNoCase(path) : 0;
        const auto index = static_cast<std::int32_t>(nodes.size());
        if (parent >= 0) {
            // Children are prepended, as the disc's archives have them.
            n.nextSibling = nodes[static_cast<std::size_t>(parent)].firstChild;
            nodes[static_cast<std::size_t>(parent)].firstChild = index;
        }
        nodes.push_back(n);
        return index;
    };
    addNode(-1, "\\", "\\", -1);
    std::map<std::string, std::int32_t> dirs;
    std::vector<std::int32_t> fileNodes;
    for (std::size_t i = 0; i < files.size(); ++i) {
        std::vector<std::string_view> parts;
        for (std::string_view p : str::split(files[i].path, '\\'))
            if (!p.empty())
                parts.push_back(p);
        std::int32_t parent = 0;
        std::string dirPath;
        for (std::size_t k = 0; k + 1 < parts.size(); ++k) {
            dirPath += "\\" + std::string(parts[k]);
            const auto it = dirs.find(str::lower(dirPath));
            parent = it != dirs.end() ? it->second
                                      : (dirs[str::lower(dirPath)] = addNode(parent, parts[k], dirPath, -1));
        }
        fileNodes.push_back(
            addNode(parent, parts.empty() ? "" : parts.back(), files[i].path, static_cast<std::int32_t>(i)));
    }

    const std::uint32_t fileTableBytes = static_cast<std::uint32_t>(files.size() * 28);
    const std::size_t nodeTableOffset = alignUp(0x40 + fileTableBytes, 16);
    const std::size_t stringOffset = alignUp(nodeTableOffset + nodes.size() * 24, 16);
    std::vector<std::byte> out(stringOffset + strings.size());
    std::memcpy(out.data() + stringOffset, strings.data(), strings.size());

    // The data, each distinct content once.
    std::map<std::vector<std::byte>, std::uint32_t> stored;
    std::vector<std::uint32_t> offsets;
    std::uint32_t shared = 0;
    for (const MgfFile& f : files) {
        if (const auto it = stored.find(f.data); it != stored.end()) {
            offsets.push_back(it->second);
            ++shared;
            continue;
        }
        out.resize(alignUp(out.size(), dataAlign));
        const auto offset = static_cast<std::uint32_t>(out.size());
        out.insert(out.end(), f.data.begin(), f.data.end());
        stored.emplace(f.data, offset);
        offsets.push_back(offset);
    }
    out.resize(alignUp(out.size(), 0x800));

    putU32(out, 0x00, 0x2066676D);
    putU32(out, 0x04, 0x5A5A0102);
    putU32(out, 0x08, dataAlign);
    putU32(out, 0x0C, static_cast<std::uint32_t>(files.size()));
    putU32(out, 0x10, fileTableBytes);
    putU32(out, 0x14, 0x40);
    putU32(out, 0x18, static_cast<std::uint32_t>(nodes.size()));
    putU32(out, 0x1C, static_cast<std::uint32_t>(nodes.size() * 24));
    putU32(out, 0x20, static_cast<std::uint32_t>(nodeTableOffset));
    putU32(out, 0x24, static_cast<std::uint32_t>(strings.size()));
    putU32(out, 0x28, static_cast<std::uint32_t>(stringOffset));
    putU32(out, 0x2C, shared);
    putU32(out, 0x30, 0x800);
    for (std::size_t i = 0; i < files.size(); ++i) {
        const std::size_t at = 0x40 + i * 28;
        putU32(out, at + 0x00, 0xDEADBEEF); // a tool's pointer on the disc
        putU32(out, at + 0x04, static_cast<std::uint32_t>(fileNodes[i]));
        putU32(out, at + 0x08, files[i].mtime);
        putU32(out, at + 0x0C, crc32::update(files[i].data));
        putU32(out, at + 0x10, crc32::hashStringNoCase(files[i].path));
        putU32(out, at + 0x14, static_cast<std::uint32_t>(files[i].data.size()));
        putU32(out, at + 0x18, offsets[i]);
    }
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const std::size_t at = nodeTableOffset + i * 24;
        putU32(out, at + 0x00, nodes[i].dirHash);
        putU32(out, at + 0x04, static_cast<std::uint32_t>(nodes[i].parent));
        putU32(out, at + 0x08, static_cast<std::uint32_t>(nodes[i].firstChild));
        putU32(out, at + 0x0C, static_cast<std::uint32_t>(nodes[i].nextSibling));
        putU32(out, at + 0x10, nodes[i].nameOffset);
        putU32(out, at + 0x14, static_cast<std::uint32_t>(nodes[i].fileIndex));
    }
    return out;
}

std::vector<std::byte> makePackedMgf(std::span<const std::byte> archive, std::uint32_t blockSize,
                                     const ZlibCompressor& compress) {
    const std::size_t blockCount = (archive.size() + blockSize - 1) / blockSize;
    std::vector<std::vector<std::byte>> streams;
    for (std::size_t i = 0; i < blockCount; ++i) {
        const auto block =
            archive.subspan(i * blockSize, std::min<std::size_t>(blockSize, archive.size() - i * blockSize));
        streams.push_back(compress ? compress(block) : zlibStored(block));
    }
    const auto tableBytes = static_cast<std::uint32_t>(blockCount * 12);
    std::vector<std::byte> out(0x20 + tableBytes);
    std::uint32_t at = 0x20 + tableBytes, maxPacked = 0;
    for (std::size_t i = 0; i < blockCount; ++i) {
        const auto size = static_cast<std::uint32_t>(streams[i].size());
        putU32(out, 0x20 + i * 12 + 0, at);
        putU32(out, 0x20 + i * 12 + 4, size);
        putU32(out, 0x20 + i * 12 + 8, crc32::update(streams[i]));
        at += size;
        maxPacked = std::max(maxPacked, size);
    }
    putU32(out, 0x04, 0xC5735A0F);
    putU32(out, 0x08, static_cast<std::uint32_t>(blockCount));
    putU32(out, 0x0C, static_cast<std::uint32_t>(archive.size()));
    putU32(out, 0x10, maxPacked);
    putU32(out, 0x14, blockSize);
    putU32(out, 0x18, tableBytes);
    putU32(out, 0x00, crc32::update(std::span<const std::byte>(out).subspan(4)));
    for (const auto& s : streams)
        out.insert(out.end(), s.begin(), s.end());
    out.resize(alignUp(out.size(), 0x800));
    return out;
}

std::vector<std::byte> makeXbe(std::uint32_t titleId, std::string_view titleName) {
    std::vector<std::byte> out(0x1000);
    const char magic[] = "XBEH";
    for (std::size_t i = 0; i < 4; ++i)
        out[i] = std::byte(magic[i]);
    putU32(out, 0x104, 0x10000); // base address
    putU32(out, 0x108, 0x1000);  // size of the headers
    putU32(out, 0x118, 0x10178); // certificate address
    const std::size_t cert = 0x178;
    putU32(out, cert + 0x00, 0x1D0);
    putU32(out, cert + 0x08, titleId);
    for (std::size_t i = 0; i < titleName.size() && i < 39; ++i)
        putU16(out, cert + 0x0C + 2 * i, static_cast<std::uint8_t>(titleName[i]));
    putU32(out, cert + 0xA8, 0);          // disk number
    putU32(out, cert + 0xAC, 0x00000001); // version
    // One section, ".data" (kXbeDataAddress), its bytes the file's from
    // kXbeDataOffset, so that the image parses as an executable too.
    putU32(out, 0x11C, 1);       // section count
    putU32(out, 0x120, 0x10400); // section headers
    const std::size_t section = 0x400;
    putU32(out, section + 0x04, kXbeDataAddress);
    putU32(out, section + 0x08, kXbeDataSize);
    putU32(out, section + 0x0C, kXbeDataOffset);
    putU32(out, section + 0x10, kXbeDataSize);
    putU32(out, section + 0x14, 0x10440); // name
    const char name[] = ".data";
    for (std::size_t i = 0; i < 5; ++i)
        out[0x440 + i] = std::byte(name[i]);
    return out;
}

std::vector<std::byte> makeXdvdfsImage(const std::vector<DiscFile>& files) {
    constexpr std::size_t kSector = 2048;
    // The folders, each with its children by upper-case name (the order of
    // the disc's search trees).
    struct Child {
        std::string name;
        int folder = -1; // index into folders, or -1 for a file
        std::size_t file = 0;
    };
    struct Folder {
        std::map<std::string, Child> children;
        std::vector<std::byte> table;
        std::uint32_t sector = 0;
    };
    std::vector<Folder> folders(1);
    for (std::size_t i = 0; i < files.size(); ++i) {
        std::size_t at = 0;
        const auto parts = str::split(files[i].path, '/');
        for (std::size_t k = 0; k < parts.size(); ++k) {
            const bool last = k + 1 == parts.size();
            const std::string key = str::upper(parts[k]);
            if (!folders[at].children.contains(key)) {
                Child c;
                c.name = std::string(parts[k]);
                if (last) {
                    c.file = i;
                } else {
                    c.folder = static_cast<int>(folders.size());
                    folders.emplace_back();
                }
                folders[at].children.emplace(key, std::move(c));
            }
            if (!last)
                at = static_cast<std::size_t>(folders[at].children.at(key).folder);
        }
    }

    // Each folder's table: a balanced search tree laid out root first, each
    // entry 4-byte aligned and never across a sector, 0xFF in the gaps.
    struct Laid {
        std::size_t offset = 0;
        const Child* child = nullptr;
        std::size_t left = 0, right = 0;
    };
    std::vector<std::vector<Laid>> layouts(folders.size());
    for (std::size_t f = 0; f < folders.size(); ++f) {
        std::vector<const Child*> sorted;
        for (const auto& entry : folders[f].children)
            sorted.push_back(&entry.second);
        std::size_t end = 0;
        std::vector<Laid>& laid = layouts[f];
        constexpr std::size_t kNone = SIZE_MAX;
        auto place = [&](auto&& self, std::size_t lo, std::size_t hi) -> std::size_t {
            if (lo >= hi)
                return kNone;
            const std::size_t mid = (lo + hi) / 2;
            const std::size_t size = alignUp(14 + sorted[mid]->name.size(), 4);
            if (end % kSector + size > kSector)
                end = alignUp(end, kSector);
            const std::size_t index = laid.size();
            laid.push_back({end, sorted[mid]});
            end += size;
            const std::size_t left = self(self, lo, mid);
            const std::size_t right = self(self, mid + 1, hi);
            laid[index].left = left == kNone ? 0 : laid[left].offset;
            laid[index].right = right == kNone ? 0 : laid[right].offset;
            return index;
        };
        place(place, 0, sorted.size());
        folders[f].table.assign(end, std::byte{0xFF});
    }
    // Sectors: the tables first, then the files' data.
    std::uint32_t next = 33; // the volume descriptor is sector 32
    for (Folder& f : folders) {
        if (f.table.empty())
            continue;
        f.sector = next;
        next += static_cast<std::uint32_t>(alignUp(f.table.size(), kSector) / kSector);
    }
    std::vector<std::uint32_t> fileSectors(files.size());
    for (std::size_t i = 0; i < files.size(); ++i) {
        fileSectors[i] = next;
        next += static_cast<std::uint32_t>(alignUp(files[i].data.size(), kSector) / kSector);
    }
    for (std::size_t f = 0; f < folders.size(); ++f) {
        std::vector<std::byte>& t = folders[f].table;
        for (const Laid& l : layouts[f]) {
            const Child& c = *l.child;
            const bool isFolder = c.folder >= 0;
            const Folder* sub = isFolder ? &folders[static_cast<std::size_t>(c.folder)] : nullptr;
            putU16(t, l.offset + 0, static_cast<std::uint16_t>(l.left / 4));
            putU16(t, l.offset + 2, static_cast<std::uint16_t>(l.right / 4));
            putU32(t, l.offset + 4, isFolder ? sub->sector : fileSectors[c.file]);
            putU32(t, l.offset + 8,
                   static_cast<std::uint32_t>(isFolder ? sub->table.size() : files[c.file].data.size()));
            t[l.offset + 12] = std::byte{static_cast<std::uint8_t>(isFolder ? 0x10 : 0x20)};
            t[l.offset + 13] = std::byte{static_cast<std::uint8_t>(c.name.size())};
            std::memcpy(t.data() + l.offset + 14, c.name.data(), c.name.size());
        }
    }

    std::vector<std::byte> out(std::size_t(next) * kSector);
    constexpr std::string_view kMagic = "MICROSOFT*XBOX*MEDIA";
    const std::size_t vd = 32 * kSector;
    std::memcpy(out.data() + vd, kMagic.data(), kMagic.size());
    putU32(out, vd + 0x14, folders[0].sector);
    putU32(out, vd + 0x18, static_cast<std::uint32_t>(folders[0].table.size()));
    putU32(out, vd + 0x1C, 0xD5C3C000u); // a mastering time (FILETIME, 2002)
    putU32(out, vd + 0x20, 0x01C25570u);
    std::memcpy(out.data() + vd + 0x7EC, kMagic.data(), kMagic.size());
    for (const Folder& f : folders)
        if (!f.table.empty())
            std::memcpy(out.data() + std::size_t(f.sector) * kSector, f.table.data(), f.table.size());
    for (std::size_t i = 0; i < files.size(); ++i)
        if (!files[i].data.empty())
            std::memcpy(out.data() + std::size_t(fileSectors[i]) * kSector, files[i].data.data(),
                        files[i].data.size());
    return out;
}

std::vector<DiscFile> minimalDiscFiles() {
    return {
        {"default.xbe", makeXbe(vfs::kMechAssaultTitleId, "MechAssault")},
        {"Common.mgf",
         makePackedMgf(makeMgfArchive({{"\\Missions\\campaign.ini", bytesOf("[Campaign]\r\n")}}))},
        {"text.mgf", makeMgfArchive({{"\\Text\\English\\Credits.mgText", bytesOf("credits")}})},
        {"movies.mgf", makeMgfArchive({})},
        {"Audio/SFX.d1Bank", bytesOf("bank")},
    };
}

void writeMinimalDisc(const std::filesystem::path& dir) {
    for (const DiscFile& f : minimalDiscFiles())
        writeFile(dir / str::toPath(f.path), f.data);
}

} // namespace ma::test
