#pragma once

#include "vfs/FileSystem.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ma::vfs {

// The Xbox DVD file system (XDVDFS), read-only: an image holding only the
// game partition (an "XISO", partition at byte 0) or a full dump of the disc
// (the game partition further in). Format: docs/formats/xdvdfs.md.
//
// The directory tree is read once when the image is opened; names are
// matched without regard to case, as the Xbox does. File data is contiguous
// on the disc, so a file is read straight from the image by sector, never
// copied.
class XdvdfsImage final : public FileSystem {
public:
    static constexpr std::uint32_t kSectorSize = 2048;
    // The volume descriptor is sector 32 of the game partition.
    static constexpr std::uint64_t kVolumeDescriptorOffset = 32 * kSectorSize;
    static constexpr std::string_view kMagic = "MICROSOFT*XBOX*MEDIA";
    // The magic is repeated at this offset inside the descriptor.
    static constexpr std::uint32_t kMagicRepeatOffset = 0x7EC;
    // Where the game partition starts: an XISO (0), and full XGD1, XGD2 and
    // XGD3 dumps; probed in this order.
    static constexpr std::array<std::uint64_t, 4> kPartitionOffsets = {0, 0x18300000, 0x0FD90000, 0x02080000};

    // Opens an image file. Returns nullptr (and sets `error`) when it holds no
    // readable XDVDFS volume.
    static std::shared_ptr<XdvdfsImage> openImage(const std::filesystem::path& path,
                                                  std::string* error = nullptr);
    static std::shared_ptr<XdvdfsImage> openImage(std::shared_ptr<const RandomAccessFile> image,
                                                  std::string label, std::string* error = nullptr);

    // The partition offset of the first XDVDFS volume descriptor found, or
    // std::nullopt. Cheap: reads at most four descriptors.
    static std::optional<std::uint64_t> probe(const RandomAccessFile& image);

    std::uint64_t partitionOffset() const { return m_partition; }
    std::uint32_t rootSector() const { return m_rootSector; }
    std::uint32_t rootSize() const { return m_rootSize; }
    // The mastering time (a Windows FILETIME), also given as every entry's
    // mtime since XDVDFS keeps no per-file times.
    std::uint64_t creationTime() const { return m_creationTime; }
    std::size_t fileCount() const { return m_fileCount; }
    std::size_t directoryCount() const { return m_directoryCount; }

    std::string describe() const override;
    std::shared_ptr<RandomAccessFile> open(std::string_view path) const override;
    bool exists(std::string_view path) const override;
    std::optional<EntryInfo> stat(std::string_view path) const override;
    void forEachFile(const std::function<void(const EntryInfo&)>& fn) const override;

    // One directory table entry, as stored.
    struct DirectoryEntry {
        std::uint32_t sector = 0;
        std::uint32_t size = 0;
        std::uint8_t attributes = 0; // FILE_ATTRIBUTE_*: 0x10 directory
        std::string name;            // 8-bit, as stored
    };
    // Parses one directory table (the AVL tree of entries starting at index
    // 0). Entries come in tree order (left subtree, entry, right subtree).
    // Returns false (and sets `error`) when the table is malformed.
    static bool parseDirectory(std::span<const std::byte> table, std::vector<DirectoryEntry>& out,
                               std::string* error = nullptr);

private:
    struct Entry {
        std::uint64_t offset = 0; // byte offset of the data in the image
        std::uint64_t size = 0;
        bool isDirectory = false;
    };

    XdvdfsImage() = default;
    bool load(std::string* error);
    // Reads a directory table and, depth first, the tables of its folders.
    // `tables` holds the sectors of the tables read so far: a damaged image
    // whose folders name one table twice would otherwise be walked without
    // end.
    bool readDirectory(std::uint32_t sector, std::uint32_t size, const std::string& prefix, int depth,
                       std::unordered_set<std::uint32_t>& tables, std::string* error);

    std::shared_ptr<const RandomAccessFile> m_image;
    std::string m_label;
    std::uint64_t m_partition = 0;
    std::uint32_t m_rootSector = 0;
    std::uint32_t m_rootSize = 0;
    std::uint64_t m_creationTime = 0;
    std::size_t m_fileCount = 0;
    std::size_t m_directoryCount = 0;
    std::size_t m_filesPastEnd = 0;
    std::unordered_map<std::string, Entry> m_entries; // by lower-case path; "" is the root
};

} // namespace ma::vfs
