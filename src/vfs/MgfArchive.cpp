#include "vfs/MgfArchive.h"

#include "core/Crc32.h"
#include "core/StringUtil.h"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <utility>

namespace ma::vfs {
namespace {

void setError(std::string* error, std::string msg) {
    if (error)
        *error = std::move(msg);
}

bool validIndex(std::int32_t index, std::size_t count) {
    return index == -1 || (index >= 0 && static_cast<std::size_t>(index) < count);
}

// Reads `bytes` bytes at `offset` a piece at a time. A packed archive's size
// is only what its header claims, so a damaged table size could otherwise
// cost an allocation of up to that size (about 1.4 GB from a file of 140 KB)
// before the first block that cannot be inflated stops the read; this way
// the memory used never runs far ahead of the bytes actually read.
template <class T>
bool readTable(const RandomAccessFile& file, std::uint64_t offset, std::uint32_t bytes, std::vector<T>& out) {
    static_assert(sizeof(T) == 1);
    constexpr std::size_t kPiece = std::size_t(1) << 20;
    out.clear();
    out.reserve(std::min<std::size_t>(bytes, kPiece));
    while (out.size() < bytes) {
        const std::size_t done = out.size();
        const std::size_t n = std::min<std::size_t>(kPiece, bytes - done);
        out.resize(done + n);
        if (!file.readExact(offset + done, std::as_writable_bytes(std::span(out).subspan(done, n))))
            return false;
    }
    return true;
}

} // namespace

std::shared_ptr<MgfArchive> MgfArchive::openArchive(const std::filesystem::path& path, std::string* error,
                                                    bool readTree) {
    std::shared_ptr<const RandomAccessFile> file = OsFile::open(path);
    if (!file) {
        setError(error, std::format("cannot open '{}'", str::fromPath(path)));
        return nullptr;
    }
    return openArchive(std::move(file), str::fromPath(path.filename()), error, readTree);
}

std::shared_ptr<MgfArchive> MgfArchive::openArchive(std::shared_ptr<const RandomAccessFile> file,
                                                    std::string label, std::string* error, bool readTree) {
    if (!file) {
        setError(error, "no file");
        return nullptr;
    }
    std::shared_ptr<MgfArchive> a(new MgfArchive());
    a->m_label = std::move(label);
    std::array<std::byte, 8> head{};
    if (file->readExact(0, head) && PackedMgf::isPacked(head)) {
        std::string packError;
        auto packed = PackedMgf::open(file, &packError);
        if (!packed) {
            setError(error, std::format("{}: {}", a->m_label, packError));
            return nullptr;
        }
        a->m_packed = packed;
        a->m_data = std::move(packed);
    } else {
        a->m_data = std::move(file);
    }
    std::string loadError;
    if (!a->load(readTree, &loadError)) {
        setError(error, std::format("{}: {}", a->m_label, loadError));
        return nullptr;
    }
    return a;
}

// MA 0x00020970 FileManager::LoadMgfDirectory, the reading part: the header
// and its three checks in order, then the file table from its offset.
bool MgfArchive::load(bool readTree, std::string* error) {
    std::array<std::byte, kHeaderSize> raw{};
    if (!m_data->readExact(0, raw)) {
        setError(error, "too small for an mgf header");
        return false;
    }
    const auto u32 = [&](std::size_t at) { return loadLE<std::uint32_t>(raw.data() + at); };
    Header& h = m_header;
    h.magic = u32(0x00);
    h.version = u32(0x04);
    h.dataAlign = u32(0x08);
    h.fileCount = u32(0x0C);
    h.fileTableBytes = u32(0x10);
    h.fileTableOffset = u32(0x14);
    h.nodeCount = u32(0x18);
    h.nodeTableBytes = u32(0x1C);
    h.nodeTableOffset = u32(0x20);
    h.stringBytes = u32(0x24);
    h.stringOffset = u32(0x28);
    h.sharedCount = u32(0x2C);
    h.archiveAlign = u32(0x30);
    if (h.magic != kMagic) {
        setError(error, std::format("not an mgf archive (magic 0x{:08X})", h.magic));
        return false;
    }
    if (h.version != kVersion) {
        setError(error, std::format("unsupported mgf version 0x{:08X}", h.version));
        return false;
    }
    if (std::uint64_t(h.fileCount) * kFileEntrySize != h.fileTableBytes) {
        setError(error, std::format("file table of {} bytes for {} files", h.fileTableBytes, h.fileCount));
        return false;
    }
    // Each table's place is checked before it is allocated: a damaged size
    // could ask for gigabytes.
    if (std::uint64_t(h.fileTableOffset) + h.fileTableBytes > m_data->size()) {
        setError(error, "the file table lies past the end of the archive");
        return false;
    }
    std::vector<std::byte> table;
    if (!readTable(*m_data, h.fileTableOffset, h.fileTableBytes, table)) {
        setError(error, "cannot read the file table");
        return false;
    }
    m_entries.resize(h.fileCount);
    for (std::size_t i = 0; i < h.fileCount; ++i) {
        const std::byte* e = table.data() + i * kFileEntrySize;
        FileEntry& f = m_entries[i];
        f.node = loadLE<std::int32_t>(e + 0x04);
        f.mtime = loadLE<std::uint32_t>(e + 0x08);
        f.crc = loadLE<std::uint32_t>(e + 0x0C);
        f.hash = loadLE<std::uint32_t>(e + 0x10);
        f.size = loadLE<std::uint32_t>(e + 0x14);
        f.offset = loadLE<std::uint32_t>(e + 0x18);
        m_byHash.try_emplace(f.hash, i);
    }
    // Without the tree an entry has no node (the original zeroes the field).
    if (!readTree || h.nodeCount == 0) {
        for (FileEntry& f : m_entries)
            f.node = -1;
        return true;
    }
    return loadTree(error);
}

bool MgfArchive::loadTree(std::string* error) {
    const Header& h = m_header;
    if (std::uint64_t(h.nodeCount) * kNodeSize != h.nodeTableBytes) {
        setError(error, std::format("node table of {} bytes for {} nodes", h.nodeTableBytes, h.nodeCount));
        return false;
    }
    if (std::uint64_t(h.nodeTableOffset) + h.nodeTableBytes > m_data->size() ||
        std::uint64_t(h.stringOffset) + h.stringBytes > m_data->size()) {
        setError(error, "the directory tree lies past the end of the archive");
        return false;
    }
    std::vector<std::byte> table;
    if (!readTable(*m_data, h.nodeTableOffset, h.nodeTableBytes, table)) {
        setError(error, "cannot read the node table");
        return false;
    }
    if (!readTable(*m_data, h.stringOffset, h.stringBytes, m_strings)) {
        setError(error, "cannot read the string table");
        return false;
    }
    m_nodes.resize(h.nodeCount);
    for (std::size_t i = 0; i < h.nodeCount; ++i) {
        const std::byte* e = table.data() + i * kNodeSize;
        Node& n = m_nodes[i];
        n.dirHash = loadLE<std::uint32_t>(e + 0x00);
        n.parent = loadLE<std::int32_t>(e + 0x04);
        n.firstChild = loadLE<std::int32_t>(e + 0x08);
        n.nextSibling = loadLE<std::int32_t>(e + 0x0C);
        n.nameOffset = loadLE<std::uint32_t>(e + 0x10);
        n.fileIndex = loadLE<std::int32_t>(e + 0x14);
        // OpenMA: the original turns indices into pointers unchecked.
        if (!validIndex(n.parent, h.nodeCount) || !validIndex(n.firstChild, h.nodeCount) ||
            !validIndex(n.nextSibling, h.nodeCount) || !validIndex(n.fileIndex, h.fileCount)) {
            setError(error, std::format("node {} links outside the tables", i));
            m_nodes.clear();
            return false;
        }
    }
    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        if (!validIndex(m_entries[i].node, h.nodeCount)) {
            setError(error, std::format("file {} names node {} of {}", i, m_entries[i].node, h.nodeCount));
            m_nodes.clear();
            return false;
        }
    }
    for (std::size_t i = 0; i < m_nodes.size(); ++i) {
        const std::string key = str::normalizeVirtualPath(nodePath(i));
        if (m_nodes[i].fileIndex < 0)
            m_dirs.try_emplace(key, i);
    }
    for (std::size_t i = 0; i < m_entries.size(); ++i)
        if (m_entries[i].node >= 0)
            m_byPath.try_emplace(str::normalizeVirtualPath(entryPath(i)), i);
    return true;
}

std::string_view MgfArchive::nodeName(std::size_t node) const {
    if (node >= m_nodes.size())
        return {};
    const std::uint32_t off = m_nodes[node].nameOffset;
    // Offset 0 is the table's "MGI" tag, never a name.
    if (off == 0 || off >= m_strings.size())
        return {};
    const std::string_view rest(m_strings.data() + off, m_strings.size() - off);
    return rest.substr(0, rest.find('\0'));
}

std::string MgfArchive::nodePath(std::size_t node) const {
    if (node >= m_nodes.size())
        return {};
    // The names from the node up to the root; a broken parent chain stops
    // after as many steps as there are nodes.
    std::vector<std::string_view> names{nodeName(node)};
    std::int32_t parent = m_nodes[node].parent;
    for (std::size_t steps = 0; parent >= 0 && steps < m_nodes.size(); ++steps) {
        names.push_back(nodeName(static_cast<std::size_t>(parent)));
        parent = m_nodes[static_cast<std::size_t>(parent)].parent;
    }
    // From the root down: '\' after every name but the root's and the node's.
    std::string out;
    for (std::size_t i = names.size(); i-- > 0;) {
        out += names[i];
        if (i != 0 && i != names.size() - 1)
            out += '\\';
    }
    return out;
}

std::string MgfArchive::entryPath(std::size_t index) const {
    if (index >= m_entries.size() || m_entries[index].node < 0)
        return {};
    return nodePath(static_cast<std::size_t>(m_entries[index].node));
}

const MgfArchive::FileEntry* MgfArchive::findByHash(std::uint32_t hash) const {
    const auto it = m_byHash.find(hash);
    return it == m_byHash.end() ? nullptr : &m_entries[it->second];
}

std::shared_ptr<RandomAccessFile> MgfArchive::openEntry(const FileEntry& entry) const {
    if (std::uint64_t(entry.offset) + entry.size > m_data->size())
        return nullptr;
    return std::make_shared<SubFile>(m_data, entry.offset, entry.size);
}

bool MgfArchive::verify(std::string* error) const {
    if (m_packed && !m_packed->verify(error))
        return false;
    // Each stored range once, in file order (packed blocks are then
    // inflated once each).
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> crcs;
    for (const FileEntry& f : m_entries)
        crcs.emplace(std::pair(f.offset, f.size), 0);
    std::vector<std::byte> buffer(1 << 20);
    for (auto& [range, crc] : crcs) {
        const auto [offset, size] = range;
        if (std::uint64_t(offset) + size > m_data->size()) {
            setError(error, std::format("data at 0x{:x} ({} bytes) lies outside the archive", offset, size));
            return false;
        }
        crc = crc32::kSeed;
        for (std::uint32_t done = 0; done < size;) {
            const std::uint32_t n =
                std::min<std::uint32_t>(size - done, static_cast<std::uint32_t>(buffer.size()));
            const auto chunk = std::span(buffer).first(n);
            if (!m_data->readExact(std::uint64_t(offset) + done, chunk)) {
                setError(error, std::format("cannot read the data at 0x{:x}", offset + done));
                return false;
            }
            crc = crc32::update(chunk, crc);
            done += n;
        }
    }
    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        const FileEntry& f = m_entries[i];
        if (const std::uint32_t crc = crcs.at({f.offset, f.size}); crc != f.crc) {
            setError(error, std::format("file {} ({}): content CRC 0x{:08x}, stored 0x{:08x}", i,
                                        entryPath(i), crc, f.crc));
            return false;
        }
        if (!hasTree())
            continue;
        if (f.node < 0) {
            setError(error, std::format("file {} has no node", i));
            return false;
        }
        const std::string path = entryPath(i);
        if (const std::uint32_t hash = crc32::hashStringNoCase(path); hash != f.hash) {
            setError(error,
                     std::format("file {} ({}): path hash 0x{:08x}, stored 0x{:08x}", i, path, hash, f.hash));
            return false;
        }
    }
    for (std::size_t i = 0; i < m_nodes.size(); ++i) {
        if (m_nodes[i].fileIndex >= 0)
            continue;
        const std::string path = nodePath(i);
        if (const std::uint32_t hash = crc32::hashStringNoCase(path); hash != m_nodes[i].dirHash) {
            setError(error, std::format("folder {} ({}): hash 0x{:08x}, stored 0x{:08x}", i, path, hash,
                                        m_nodes[i].dirHash));
            return false;
        }
    }
    return true;
}

std::string MgfArchive::describe() const {
    return std::format("{} archive {}", m_packed ? "packed" : "mgf", m_label);
}

std::shared_ptr<RandomAccessFile> MgfArchive::open(std::string_view path) const {
    const auto it = m_byPath.find(str::normalizeVirtualPath(path));
    return it == m_byPath.end() ? nullptr : openEntry(m_entries[it->second]);
}

bool MgfArchive::exists(std::string_view path) const {
    return m_byPath.contains(str::normalizeVirtualPath(path));
}

std::optional<EntryInfo> MgfArchive::stat(std::string_view path) const {
    const std::string key = str::normalizeVirtualPath(path);
    if (const auto it = m_byPath.find(key); it != m_byPath.end()) {
        const FileEntry& f = m_entries[it->second];
        return EntryInfo{key, f.size, false, f.mtime};
    }
    if (m_dirs.contains(key))
        return EntryInfo{key, 0, true, 0};
    return std::nullopt;
}

void MgfArchive::forEachFile(const std::function<void(const EntryInfo&)>& fn) const {
    for (const auto& [key, index] : m_byPath) {
        const FileEntry& f = m_entries[index];
        fn(EntryInfo{key, f.size, false, f.mtime});
    }
}

} // namespace ma::vfs
