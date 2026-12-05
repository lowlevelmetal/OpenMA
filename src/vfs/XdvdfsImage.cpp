#include "vfs/XdvdfsImage.h"

#include "core/Log.h"
#include "core/StringUtil.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <format>
#include <unordered_set>

namespace ma::vfs {
namespace {

constexpr std::uint8_t kAttributeDirectory = 0x10;
// Directory nesting deeper than this is taken for a loop in a damaged image.
constexpr int kMaxDepth = 64;
// An entry: u16 left, u16 right, u32 sector, u32 size, u8 attributes, u8 name length, name.
constexpr std::size_t kEntryHeader = 14;

void setError(std::string* error, std::string msg) {
    if (error)
        *error = std::move(msg);
}

// Windows FILETIME (100 ns since 1601) to Unix seconds.
std::int64_t fileTimeToUnix(std::uint64_t ft) {
    constexpr std::uint64_t kEpochDelta = 116444736000000000ull;
    return ft > kEpochDelta ? static_cast<std::int64_t>((ft - kEpochDelta) / 10000000ull) : 0;
}

bool hasMagic(const RandomAccessFile& image, std::uint64_t offset) {
    std::array<std::byte, XdvdfsImage::kMagic.size()> magic{};
    return image.readExact(offset, magic) &&
           std::memcmp(magic.data(), XdvdfsImage::kMagic.data(), magic.size()) == 0;
}

} // namespace

std::optional<std::uint64_t> XdvdfsImage::probe(const RandomAccessFile& image) {
    for (const std::uint64_t base : kPartitionOffsets) {
        const std::uint64_t vd = base + kVolumeDescriptorOffset;
        if (vd + kSectorSize > image.size())
            continue;
        if (hasMagic(image, vd) && hasMagic(image, vd + kMagicRepeatOffset))
            return base;
    }
    return std::nullopt;
}

std::shared_ptr<XdvdfsImage> XdvdfsImage::openImage(const std::filesystem::path& path, std::string* error) {
    std::shared_ptr<const RandomAccessFile> file = OsFile::open(path);
    if (!file) {
        setError(error, std::format("cannot open '{}'", str::fromPath(path)));
        return nullptr;
    }
    return openImage(std::move(file), str::fromPath(path), error);
}

std::shared_ptr<XdvdfsImage> XdvdfsImage::openImage(std::shared_ptr<const RandomAccessFile> image,
                                                    std::string label, std::string* error) {
    if (!image) {
        setError(error, "no image");
        return nullptr;
    }
    std::shared_ptr<XdvdfsImage> fs(new XdvdfsImage());
    fs->m_image = std::move(image);
    fs->m_label = std::move(label);
    if (!fs->load(error))
        return nullptr;
    return fs;
}

bool XdvdfsImage::load(std::string* error) {
    const auto base = probe(*m_image);
    if (!base) {
        setError(error, "no Xbox disc volume (XDVDFS descriptor \"MICROSOFT*XBOX*MEDIA\") found");
        return false;
    }
    m_partition = *base;
    std::array<std::byte, 0x1C> vd{};
    if (!m_image->readExact(m_partition + kVolumeDescriptorOffset, vd)) {
        setError(error, "cannot read the volume descriptor");
        return false;
    }
    m_rootSector = loadLE<std::uint32_t>(vd.data() + 0x14);
    m_rootSize = loadLE<std::uint32_t>(vd.data() + 0x18);
    std::array<std::byte, 8> time{};
    if (m_image->readExact(m_partition + kVolumeDescriptorOffset + 0x1C, time))
        m_creationTime = loadLE<std::uint64_t>(time.data());
    m_entries.clear();
    m_fileCount = 0;
    m_directoryCount = 0;
    m_entries.emplace("", Entry{m_partition + std::uint64_t(m_rootSector) * kSectorSize, m_rootSize, true});
    m_filesPastEnd = 0;
    if (!readTree(error))
        return false;
    // A cut image: those files do not open.
    if (m_filesPastEnd)
        log::warn("vfs: {}: {} files lie past the end of the image", m_label, m_filesPastEnd);
    log::debug("vfs: {}: XDVDFS at 0x{:x}, {} files in {} folders", m_label, m_partition, m_fileCount,
               m_directoryCount + 1);
    return true;
}

bool XdvdfsImage::parseDirectory(std::span<const std::byte> table, std::vector<DirectoryEntry>& out,
                                 std::string* error) {
    out.clear();
    // An empty directory has no table, or one without a valid first entry
    // (padding bytes 0xFF).
    if (table.size() < 4 || loadLE<std::uint32_t>(table.data()) == 0xFFFFFFFFu)
        return true;
    std::unordered_set<std::size_t> visited;
    // In-order walk: (offset, children pushed) pairs on an explicit stack.
    std::vector<std::pair<std::size_t, bool>> stack{{0, false}};
    while (!stack.empty()) {
        auto [offset, expanded] = stack.back();
        stack.pop_back();
        if (offset + kEntryHeader > table.size()) {
            setError(error, std::format("directory entry at 0x{:x} lies outside its table", offset));
            return false;
        }
        const std::byte* p = table.data() + offset;
        const std::uint8_t nameLength = std::to_integer<std::uint8_t>(p[13]);
        if (!expanded) {
            if (!visited.insert(offset).second) {
                setError(error, std::format("directory entry at 0x{:x} is reached twice", offset));
                return false;
            }
            if (nameLength == 0 || offset + kEntryHeader + nameLength > table.size() ||
                offset % kSectorSize + kEntryHeader + nameLength > kSectorSize) {
                setError(error, std::format("directory entry at 0x{:x} is malformed", offset));
                return false;
            }
            const std::size_t left = std::size_t(loadLE<std::uint16_t>(p)) * 4;
            const std::size_t right = std::size_t(loadLE<std::uint16_t>(p + 2)) * 4;
            if (right)
                stack.emplace_back(right, false);
            stack.emplace_back(offset, true);
            if (left)
                stack.emplace_back(left, false);
            continue;
        }
        DirectoryEntry e;
        e.sector = loadLE<std::uint32_t>(p + 4);
        e.size = loadLE<std::uint32_t>(p + 8);
        e.attributes = std::to_integer<std::uint8_t>(p[12]);
        e.name.assign(reinterpret_cast<const char*>(p + kEntryHeader), nameLength);
        out.push_back(std::move(e));
    }
    return true;
}

bool XdvdfsImage::readTree(std::string* error) {
    // Folder by folder, breadth first: only one table and its entries are
    // held at a time, whatever the depth.
    struct Folder {
        std::uint32_t sector;
        std::uint32_t size;
        std::string path;
        int depth;
    };
    std::deque<Folder> pending{{m_rootSector, m_rootSize, "", 0}};
    // The sectors of the tables read so far: a damaged image whose folders
    // name one table twice would otherwise be walked without end.
    std::unordered_set<std::uint32_t> tables;
    while (!pending.empty()) {
        const Folder folder = std::move(pending.front());
        pending.pop_front();
        const std::string& prefix = folder.path;
        if (folder.depth > kMaxDepth) {
            setError(error, std::format("folders nested deeper than {} at '{}'", kMaxDepth, prefix));
            return false;
        }
        // An empty folder has no table.
        if (folder.size == 0)
            continue;
        if (!tables.insert(folder.sector).second) {
            setError(error,
                     std::format("the folder '{}' reuses the table at sector {}", prefix, folder.sector));
            return false;
        }
        const std::uint64_t offset = m_partition + std::uint64_t(folder.sector) * kSectorSize;
        // Checked before the table is allocated: a damaged size could ask for 4 GiB.
        if (offset + folder.size > m_image->size()) {
            setError(error,
                     std::format("the folder '{}' (sector {}, {} bytes) lies past the end of the image",
                                 prefix, folder.sector, folder.size));
            return false;
        }
        std::vector<DirectoryEntry> entries;
        {
            std::vector<std::byte> table(folder.size);
            if (!m_image->readExact(offset, table)) {
                setError(error, std::format("cannot read the folder '{}' (sector {}, {} bytes)", prefix,
                                            folder.sector, folder.size));
                return false;
            }
            std::string parseError;
            if (!parseDirectory(table, entries, &parseError)) {
                setError(error, std::format("folder '{}': {}", prefix, parseError));
                return false;
            }
        }
        for (const DirectoryEntry& e : entries) {
            // A name that would not survive as a path component is skipped.
            if (e.name == "." || e.name == ".." ||
                e.name.find_first_of(std::string_view("/\\\0", 3)) != std::string::npos) {
                log::warn("vfs: {}: skipping the entry '{}' in '{}'", m_label, e.name, prefix);
                continue;
            }
            const std::string key = prefix.empty() ? str::lower(e.name) : prefix + "/" + str::lower(e.name);
            const bool isDirectory = (e.attributes & kAttributeDirectory) != 0;
            const Entry entry{m_partition + std::uint64_t(e.sector) * kSectorSize, e.size, isDirectory};
            if (!m_entries.try_emplace(key, entry).second) {
                log::warn("vfs: {}: '{}' appears twice", m_label, key);
                continue;
            }
            if (isDirectory) {
                ++m_directoryCount;
                pending.push_back({e.sector, e.size, key, folder.depth + 1});
            } else {
                ++m_fileCount;
                if (entry.offset + entry.size > m_image->size())
                    ++m_filesPastEnd;
            }
        }
    }
    return true;
}

std::string XdvdfsImage::describe() const {
    return "disc image " + m_label;
}

std::shared_ptr<RandomAccessFile> XdvdfsImage::open(std::string_view path) const {
    const auto it = m_entries.find(str::normalizeVirtualPath(path));
    if (it == m_entries.end() || it->second.isDirectory)
        return nullptr;
    const Entry& e = it->second;
    if (e.offset + e.size > m_image->size())
        return nullptr;
    return std::make_shared<SubFile>(m_image, e.offset, e.size);
}

bool XdvdfsImage::exists(std::string_view path) const {
    const auto it = m_entries.find(str::normalizeVirtualPath(path));
    return it != m_entries.end() && !it->second.isDirectory;
}

std::optional<EntryInfo> XdvdfsImage::stat(std::string_view path) const {
    const std::string key = str::normalizeVirtualPath(path);
    const auto it = m_entries.find(key);
    if (it == m_entries.end())
        return std::nullopt;
    return EntryInfo{key, it->second.isDirectory ? 0 : it->second.size, it->second.isDirectory,
                     fileTimeToUnix(m_creationTime)};
}

void XdvdfsImage::forEachFile(const std::function<void(const EntryInfo&)>& fn) const {
    const std::int64_t mtime = fileTimeToUnix(m_creationTime);
    for (const auto& [key, e] : m_entries)
        if (!e.isDirectory)
            fn(EntryInfo{key, e.size, false, mtime});
}

} // namespace ma::vfs
