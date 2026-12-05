#pragma once

#include "core/File.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

namespace ma::vfs {

// The block-compressed wrapper around an "mgf " archive (Common.mgf, every
// mission and multiplayer .mgf): a CRC'd table of blocks, each an
// independent zlib stream. Format: docs/formats/mgf.md.
//
// The original never reads one in place: its FileCopy thread inflates the
// whole file to the Xbox's cache drive (MA 0x00029190
// FileCopy::DecompressAndWrite) and the game mounts the copy. OpenMA reads
// the wrapper directly as the inner archive, inflating blocks on demand and
// keeping the last few.
class PackedMgf final : public RandomAccessFile {
public:
    static constexpr std::uint32_t kMagic = 0xC5735A0F; // the dword at +4
    static constexpr std::uint32_t kHeaderSize = 0x20;
    static constexpr std::uint32_t kBlockEntrySize = 12;
    // The original reads a packed file 128 KiB at a time (MA 0x00029b50
    // FileCopy::OnReadComplete): the header and table must lie in the first
    // read, and a block, which it assembles from at most two reads, is no
    // larger. Its carry and output buffers hold blockSize bytes; OpenMA
    // also takes no blockSize above this (0x20000 on every disc file).
    static constexpr std::uint32_t kBufferSize = 0x20000;

    struct Header {
        std::uint32_t crc = 0;   // over bytes [4, 0x20 + tableBytes)
        std::uint32_t magic = 0; // kMagic
        std::uint32_t blockCount = 0;
        std::uint32_t unpackedSize = 0;   // size of the inner archive
        std::uint32_t maxPackedBlock = 0; // largest packedSize
        std::uint32_t blockSize = 0;      // inflated size of every block but the last (0x20000)
        std::uint32_t tableBytes = 0;     // blockCount * 12
        std::uint32_t reserved = 0;
    };
    struct Block {
        std::uint32_t offset = 0; // file offset of the zlib stream
        std::uint32_t packedSize = 0;
        std::uint32_t crc = 0; // engine CRC-32 of the packed bytes
    };

    // True when `head` (at least the first 8 bytes of a file) starts a
    // packed archive.
    static bool isPacked(std::span<const std::byte> head);

    // Reads and checks the header and block table (MA 0x0002d2c0
    // Zip::ParsePackedHeader: magic, then the header CRC). Returns nullptr
    // (and sets `error`) when they are malformed. Blocks are checked as they
    // are read.
    static std::shared_ptr<PackedMgf> open(std::shared_ptr<const RandomAccessFile> file,
                                           std::string* error = nullptr);

    std::uint64_t size() const override { return m_header.unpackedSize; }
    // A short read means a block failed its CRC or did not inflate (logged).
    std::size_t readAt(std::uint64_t offset, std::span<std::byte> out) const override;

    const Header& header() const { return m_header; }
    const std::vector<Block>& blocks() const { return m_blocks; }
    // Where block `index` starts as the original finds it: the first block's
    // offset plus the packed sizes of the blocks before it (it streams the
    // file and reads no other offset from the table).
    std::uint64_t blockOffset(std::size_t index) const { return m_streamOffsets[index]; }
    // The inflated size block `index` must have.
    std::uint32_t blockUnpackedSize(std::size_t index) const;

    // Inflates block `index` after checking its CRC.
    bool decodeBlock(std::size_t index, std::vector<std::byte>& out, std::string* error = nullptr) const;

    // Checks every block (CRC, inflated size), that the table's offsets and
    // maxPackedBlock agree with the stream, and that the file holds nothing
    // after the last block but zero padding. Reads the whole file.
    bool verify(std::string* error = nullptr) const;

private:
    PackedMgf() = default;
    std::shared_ptr<const std::vector<std::byte>> block(std::size_t index) const;

    std::shared_ptr<const RandomAccessFile> m_file;
    Header m_header;
    std::vector<Block> m_blocks;
    std::vector<std::uint64_t> m_streamOffsets;

    // The last blocks inflated, most recent first.
    static constexpr std::size_t kCachedBlocks = 8;
    mutable std::mutex m_mutex;
    mutable std::list<std::pair<std::size_t, std::shared_ptr<const std::vector<std::byte>>>> m_cache;
};

} // namespace ma::vfs
