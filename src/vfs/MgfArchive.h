#pragma once

#include "vfs/FileSystem.h"
#include "vfs/PackedMgf.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace ma::vfs {

// An "mgf " archive (version 0x5A5A0102): text.mgf and movies.mgf on the
// disc, and the inside of every packed .mgf. A header, a file table, a
// directory tree and its string table. Format: docs/formats/mgf.md.
//
// The game finds files by the CRC-32 of their lower-cased path only
// (vfs::FileManager); the tree and its names are only needed to list or
// extract the files, so reading them is optional, as in the original
// (MA 0x00020970 FileManager::LoadMgfDirectory reads them only in its
// directory-tree mode, which retail never enables).
class MgfArchive final : public FileSystem {
public:
    static constexpr std::uint32_t kMagic = 0x2066676D; // "mgf "
    static constexpr std::uint32_t kVersion = 0x5A5A0102;
    static constexpr std::uint32_t kHeaderSize = 0x40;
    static constexpr std::uint32_t kFileEntrySize = 28;
    static constexpr std::uint32_t kNodeSize = 24;

    struct Header {
        std::uint32_t magic = 0;
        std::uint32_t version = 0;
        std::uint32_t dataAlign = 0;
        std::uint32_t fileCount = 0;
        std::uint32_t fileTableBytes = 0;
        std::uint32_t fileTableOffset = 0;
        std::uint32_t nodeCount = 0;
        std::uint32_t nodeTableBytes = 0;
        std::uint32_t nodeTableOffset = 0;
        std::uint32_t stringBytes = 0;
        std::uint32_t stringOffset = 0;
        std::uint32_t sharedCount = 0; // entries whose data another entry also uses
        std::uint32_t archiveAlign = 0;
    };
    // A file table entry. The first dword is a tool's pointer on the disc
    // (the game overwrites it with the archive's stream) and is not kept.
    struct FileEntry {
        std::int32_t node = -1;  // node index (-1 without a tree)
        std::uint32_t mtime = 0; // Unix seconds
        std::uint32_t crc = 0;   // engine CRC-32 of the content
        std::uint32_t hash = 0;  // hashStringNoCase of the full path
        std::uint32_t size = 0;
        std::uint32_t offset = 0; // in the archive
    };
    struct Node {
        std::uint32_t dirHash = 0; // directories: hashStringNoCase of the path; files: 0
        std::int32_t parent = -1;
        std::int32_t firstChild = -1;
        std::int32_t nextSibling = -1;
        std::uint32_t nameOffset = 0; // into the string table
        std::int32_t fileIndex = -1;  // -1 for directories
    };

    // Opens an archive from its bytes: a plain one, or a packed one
    // (vfs::PackedMgf), read through. With `readTree` the directory tree and
    // names are read too (needed for paths). Returns nullptr (and sets
    // `error`) when the header or a table is malformed.
    static std::shared_ptr<MgfArchive> openArchive(std::shared_ptr<const RandomAccessFile> file,
                                                   std::string label, std::string* error = nullptr,
                                                   bool readTree = true);
    static std::shared_ptr<MgfArchive> openArchive(const std::filesystem::path& path,
                                                   std::string* error = nullptr, bool readTree = true);

    const std::string& label() const { return m_label; }
    const Header& header() const { return m_header; }
    const std::vector<FileEntry>& entries() const { return m_entries; }
    const std::vector<Node>& nodes() const { return m_nodes; }
    bool hasTree() const { return !m_nodes.empty(); }
    // The packed wrapper, or nullptr for a plain archive.
    const PackedMgf* packed() const { return m_packed.get(); }
    // The plain archive's bytes (inflated as read for a packed one).
    const std::shared_ptr<const RandomAccessFile>& data() const { return m_data; }

    // The stored name of a node ("" when out of range or without a tree).
    std::string_view nodeName(std::size_t node) const;
    // MA 0x0001f7f0 FileManager::BuildNodePath: the names from the root down,
    // "\" + "Text" + "\English" + "\Credits.mgText". "" without a tree.
    std::string nodePath(std::size_t node) const;
    std::string entryPath(std::size_t index) const;

    // The first entry (in table order) with this path hash, or nullptr.
    const FileEntry* findByHash(std::uint32_t hash) const;
    // An entry's content, or nullptr when it lies outside the archive.
    std::shared_ptr<RandomAccessFile> openEntry(const FileEntry& entry) const;

    // Checks every entry's content CRC (each stored range once), and with a
    // tree every path hash and directory hash; for a packed archive every
    // block too. Reads the whole archive.
    bool verify(std::string* error = nullptr) const;

    // FileSystem, by the paths of the tree (nothing without one).
    std::string describe() const override;
    std::shared_ptr<RandomAccessFile> open(std::string_view path) const override;
    bool exists(std::string_view path) const override;
    std::optional<EntryInfo> stat(std::string_view path) const override;
    void forEachFile(const std::function<void(const EntryInfo&)>& fn) const override;

private:
    MgfArchive() = default;
    bool load(bool readTree, std::string* error);
    bool loadTree(std::string* error);

    std::string m_label;
    std::shared_ptr<const PackedMgf> m_packed;
    std::shared_ptr<const RandomAccessFile> m_data;
    Header m_header;
    std::vector<FileEntry> m_entries;
    std::vector<Node> m_nodes;
    std::vector<char> m_strings;
    std::unordered_map<std::uint32_t, std::size_t> m_byHash; // first entry per hash
    std::unordered_map<std::string, std::size_t> m_byPath;   // normalized path -> entry (with a tree)
    std::unordered_map<std::string, std::size_t> m_dirs;     // normalized path -> node (with a tree)
};

} // namespace ma::vfs
