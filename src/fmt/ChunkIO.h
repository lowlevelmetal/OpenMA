#pragma once

// MGIc chunk files (mgCore\FileIO\ChunkIO, MA 0x1ffe80-0x200d70): the container
// of every binary asset the engine wrote itself (PIC textures, vertex and
// index data, text tables, the bitmaps embedded in world files). Format notes:
// docs/formats/chunkio.md.
//
// File header (0x20 bytes): u32 version 0x00010000, u32 'MGIc', u32 total size,
// u32 top-level chunk count, u32 flags (bit 0: a chunk directory follows),
// u32 a word the reader keeps, u32[2] zero. Top-level chunks (16-byte header:
// tag, reserved, size including the header, child count) follow each other;
// their children (8-byte header: tag, size including the header) follow each
// other inside the parent.
//
// ChunkReader reproduces the original reader's state machine: openChunk()
// selects a top-level chunk, findChunk() walks its children from the first one
// or on from the previous hit (so readers that look for children "in order"
// fail when the order differs), chunkData() hands out the current child's
// payload. Errors keep the original's HRESULT-style codes.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ma::fmt {

// A chunk tag as the engine stores it: the first character in the lowest
// byte, so fourcc("PIC ") == 0x20434950.
constexpr std::uint32_t fourcc(const char (&s)[5]) {
    return static_cast<std::uint32_t>(static_cast<unsigned char>(s[0])) |
           static_cast<std::uint32_t>(static_cast<unsigned char>(s[1])) << 8 |
           static_cast<std::uint32_t>(static_cast<unsigned char>(s[2])) << 16 |
           static_cast<std::uint32_t>(static_cast<unsigned char>(s[3])) << 24;
}

// The tag's four characters, for messages and listings.
std::string fourccName(std::uint32_t tag);

inline constexpr std::uint32_t kChunkFileVersion = 0x00010000;
inline constexpr std::uint32_t kChunkFileMagic = 0x6349474d; // 'MGIc'
inline constexpr std::size_t kChunkFileHeaderSize = 0x20;
inline constexpr std::size_t kTopChunkHeaderSize = 0x10;
inline constexpr std::size_t kChildChunkHeaderSize = 0x08;

// The reader's last error (ChunkIO+0x19c), with the original's values.
enum class ChunkError : std::uint32_t {
    None = 0,
    InvalidArgument = 0x80070002, // a null tag or destination
    WrongMode = 0x80070003,       // not open for reading (or writing)
    ReadFailed = 0x8007000e,      // a short read
    BadVersion = 0x80070010,      // header version is not 0x00010000
    BadMagic = 0x80070011,        // not 'MGIc' (also any failed open)
    NoChunkOpen = 0x80070012,     // findChunk/chunkData without a top chunk or child
    NoTopChunk = 0x80070013,      // chunkDataSize without a top chunk
    NoChildren = 0x80070014,      // the top chunk has a child count of 0
};

// A top-level chunk as the reader records it (ChunkIO+0x180..+0x190, and the
// 20-byte chunk directory entries).
struct TopChunk {
    std::uint32_t offset = 0; // of the 16-byte header in the file
    std::uint32_t tag = 0;
    std::uint32_t reserved = 0;
    std::uint32_t size = 0; // including the header
    std::uint32_t childCount = 0;
};

class ChunkReader {
public:
    // MA 0x200a00 ChunkIO::AttachStream + 0x200850 ChunkIO::ReadHeader (and
    // 0x200770 ReadDirectory when header flag bit 0 is set). The bytes must
    // outlive the reader.
    bool open(std::span<const std::byte> data, std::string* error = nullptr);

    // MA 0x200610 ChunkIO::OpenChunk: selects the first top-level chunk with
    // this tag (through the chunk directory when the file has one) and forgets
    // the current child. False when there is none.
    bool openChunk(std::uint32_t tag);

    // MA 0x2003a0 ChunkIO::FindChunk: walks the open chunk's children for
    // `tag`, from the first child when `fromStart`, otherwise on from the end
    // of the previous hit (a miss leaves the walk at the end of the chunk).
    bool findChunk(std::uint32_t tag, bool fromStart);

    // MA 0x2004f0 ChunkIO::ReadChunkData: the current child's payload
    // (size - 8 bytes).
    std::optional<std::span<const std::byte>> chunkData();

    // MA 0x2005b0 ChunkIO::GetChunkDataSize: size - 8 of the current child.
    // Like the original it needs only a top chunk, and gives -8 (as unsigned)
    // when no child has been found.
    std::optional<std::uint32_t> chunkDataSize();

    // ReadChunkData into a fixed-size variable, as every caller in the
    // original does with a local: the payload's first sizeof(T) bytes are
    // copied over `out` (a shorter payload leaves the rest of `out` as it
    // was). The original copies the whole payload and overruns the variable
    // when the payload is longer; OpenMA copies only what fits.
    template <class T>
    bool readValue(T& out) {
        static_assert(std::is_trivially_copyable_v<T>);
        const auto data = chunkData();
        if (!data)
            return false;
        std::memcpy(&out, data->data(), std::min(sizeof(T), data->size()));
        return true;
    }

    ChunkError lastError() const { return m_error; }
    const TopChunk& currentTopChunk() const { return m_top; }
    std::uint32_t currentChildTag() const { return m_childTag; }

    std::uint32_t topChunkCount() const { return m_topCount; } // header +0x0c
    std::uint32_t headerWord14() const { return m_word14; }    // header +0x14 (ChunkIO+0x198)
    bool hasDirectory() const { return m_hasDirectory; }

private:
    bool readHeader(std::string* error);
    bool readDirectory(std::string* error);
    bool findTopChunk(std::uint32_t tag, TopChunk& out, std::uint32_t start) const;
    const TopChunk* findDirectoryEntry(std::uint32_t tag) const;
    bool readAt(std::uint64_t offset, std::size_t size, std::span<const std::byte>& out) const;

    std::span<const std::byte> m_data;
    bool m_open = false;
    ChunkError m_error = ChunkError::None;

    std::uint32_t m_topCount = 0; // ChunkIO+0x17c
    std::uint32_t m_firstTop = 0; // ChunkIO+0x194
    std::uint32_t m_word14 = 0;   // ChunkIO+0x198
    bool m_hasDirectory = false;  // ChunkIO+0x178 bit 2
    std::uint32_t m_dirCount = 0; // directory blob +4
    std::vector<TopChunk> m_dir;  // directory blob entries (its capacity, +8)

    TopChunk m_top;                // ChunkIO+0x180
    std::uint32_t m_childTag = 0;  // ChunkIO+0x164
    std::uint32_t m_childSize = 0; // ChunkIO+0x168
    std::uint32_t m_cursor = 0;    // ChunkIO+0x16c: where the next findChunk continues
    std::uint32_t m_childData = 0; // ChunkIO+0x170: offset of the current child's payload
};

// The write side (MA 0x200230 ChunkIO::WriteChunk, 0x200120 end of a top
// chunk, 0x200900 ChunkIO::WriteHeader): children are appended to the current
// top-level chunk; a different top tag closes it and starts a new one. Used by
// tests and tools to build files the reader accepts. The chunk directory
// (header flag bit 0) is not written.
class ChunkWriter {
public:
    ChunkWriter();

    // MA 0x200230 ChunkIO::WriteChunk. Like the original it refuses a zero
    // tag and an empty payload.
    bool writeChunk(std::uint32_t topTag, std::uint32_t tag, std::span<const std::byte> data);
    template <class T>
    bool writeValue(std::uint32_t topTag, std::uint32_t tag, const T& value) {
        static_assert(std::is_trivially_copyable_v<T>);
        return writeChunk(topTag, tag, std::as_bytes(std::span(&value, 1)));
    }

    void setHeaderWord14(std::uint32_t value) { m_word14 = value; }

    // MA 0x200c80 ChunkIO::Close: ends the open top chunk and writes the file
    // header (total size, top-level chunk count). The writer is spent.
    std::vector<std::byte> finish();

private:
    void endTopChunk();

    std::vector<std::byte> m_out;
    bool m_inTop = false;
    std::size_t m_topOffset = 0;
    std::uint32_t m_topTag = 0;
    std::uint32_t m_topSize = 0;
    std::uint32_t m_topChildren = 0;
    std::uint32_t m_topCount = 0;
    std::uint32_t m_word14 = 0;
};

// OpenMA: the whole chunk tree, for tools and tests. Walks the top-level
// chunks one after another to the end of the data (at most the header's count
// plus one, the original's scan limit) and the children of each to the end of
// their parent. Fails on a header or size that does not fit.
struct ChunkInfo {
    std::uint32_t tag = 0;
    std::uint32_t offset = 0; // of the chunk's header
    std::uint32_t size = 0;   // including the header
};
struct TopChunkInfo {
    TopChunk chunk;
    std::vector<ChunkInfo> children;
};
std::optional<std::vector<TopChunkInfo>> listChunks(std::span<const std::byte> data,
                                                    std::string* error = nullptr);

// True when the data starts with an MGIc header (version and magic).
bool isChunkFile(std::span<const std::byte> data);

} // namespace ma::fmt
