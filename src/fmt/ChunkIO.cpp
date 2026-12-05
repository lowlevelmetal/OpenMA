#include "fmt/ChunkIO.h"

#include "core/File.h"

#include <format>

namespace ma::fmt {
namespace {

void setError(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
}

std::uint32_t u32At(std::span<const std::byte> bytes, std::size_t offset) {
    return loadLE<std::uint32_t>(bytes.data() + offset);
}

void putU32(std::vector<std::byte>& out, std::size_t offset, std::uint32_t value) {
    for (int i = 0; i < 4; ++i)
        out[offset + static_cast<std::size_t>(i)] = static_cast<std::byte>((value >> (8 * i)) & 0xFF);
}

void appendU32(std::vector<std::byte>& out, std::uint32_t value) {
    out.resize(out.size() + 4);
    putU32(out, out.size() - 4, value);
}

} // namespace

std::string fourccName(std::uint32_t tag) {
    std::string name;
    for (int i = 0; i < 4; ++i) {
        const auto c = static_cast<char>((tag >> (8 * i)) & 0xFF);
        name += (c >= 0x20 && c < 0x7F) ? c : '?';
    }
    return name;
}

bool isChunkFile(std::span<const std::byte> data) {
    return data.size() >= kChunkFileHeaderSize && u32At(data, 0) == kChunkFileVersion &&
           u32At(data, 4) == kChunkFileMagic;
}

// --- ChunkReader -------------------------------------------------------------

bool ChunkReader::readAt(std::uint64_t offset, std::size_t size, std::span<const std::byte>& out) const {
    // StreamIO Seek + Read on a whole-file buffer: a read that runs past the
    // end comes back short, which every caller treats as a failure.
    if (offset > m_data.size() || size > m_data.size() - offset)
        return false;
    out = m_data.subspan(static_cast<std::size_t>(offset), size);
    return true;
}

// MA 0x200a00 ChunkIO::AttachStream (read mode)
bool ChunkReader::open(std::span<const std::byte> data, std::string* error) {
    *this = ChunkReader{};
    m_data = data;
    if (!readHeader(error)) {
        // AttachStream closes the stream and reports "bad magic" whatever
        // ReadHeader found wrong.
        m_error = ChunkError::BadMagic;
        m_data = {};
        return false;
    }
    m_open = true;
    return true;
}

// MA 0x200850 ChunkIO::ReadHeader
bool ChunkReader::readHeader(std::string* error) {
    std::span<const std::byte> header;
    if (!readAt(0, kChunkFileHeaderSize, header)) {
        m_error = ChunkError::ReadFailed;
        setError(error, std::format("chunk file: {} bytes, shorter than the 32-byte header", m_data.size()));
        return false;
    }
    // The magic is checked before the version.
    if (u32At(header, 4) != kChunkFileMagic) {
        m_error = ChunkError::BadMagic;
        setError(error, "chunk file: no 'MGIc' magic");
        return false;
    }
    if (u32At(header, 0) != kChunkFileVersion) {
        m_error = ChunkError::BadVersion;
        setError(error, std::format("chunk file: version {:#x}, expected 0x10000", u32At(header, 0)));
        return false;
    }
    m_word14 = u32At(header, 0x14);
    m_topCount = u32At(header, 0x0c);
    m_firstTop = static_cast<std::uint32_t>(kChunkFileHeaderSize);
    if (u32At(header, 0x10) & 1)
        return readDirectory(error);
    return true;
}

// MA 0x200770 ChunkIO::ReadDirectory: a u32-size-prefixed blob right after the
// header, {u32 size, u32 count, u32 capacity, u32 entriesOffset} and
// `capacity` 20-byte entries; the top-level chunks start after it. Never
// present in retail data.
bool ChunkReader::readDirectory(std::string* error) {
    std::span<const std::byte> sizeBytes;
    std::span<const std::byte> blob;
    if (!readAt(m_firstTop, 4, sizeBytes) || !readAt(m_firstTop, u32At(sizeBytes, 0), blob) ||
        blob.size() < 16) {
        m_error = ChunkError::ReadFailed;
        setError(error, "chunk file: truncated chunk directory");
        return false;
    }
    const std::uint32_t count = u32At(blob, 4);
    const std::uint32_t capacity = u32At(blob, 8);
    const std::uint32_t entries = u32At(blob, 12);
    // OpenMA: the original trusts these fields; a directory whose entries do
    // not lie inside it is rejected instead of read out of bounds.
    if (entries > blob.size() || capacity > (blob.size() - entries) / 20) {
        m_error = ChunkError::ReadFailed;
        setError(error, "chunk file: chunk directory entries outside the directory");
        return false;
    }
    m_dirCount = count;
    m_dir.resize(capacity);
    for (std::uint32_t i = 0; i < capacity; ++i) {
        const std::size_t at = entries + std::size_t{i} * 20;
        m_dir[i] = TopChunk{u32At(blob, at), u32At(blob, at + 4), u32At(blob, at + 8), u32At(blob, at + 12),
                            u32At(blob, at + 16)};
    }
    m_firstTop += static_cast<std::uint32_t>(blob.size());
    m_hasDirectory = true;
    return true;
}

// MA 0x200040 ChunkIO::FindDirectoryEntry: the first of the directory's
// `capacity` entries with this tag.
const TopChunk* ChunkReader::findDirectoryEntry(std::uint32_t tag) const {
    for (const auto& entry : m_dir)
        if (entry.tag == tag)
            return &entry;
    return nullptr;
}

// MA 0x200090 ChunkIO::FindTopChunk: reads 16-byte headers from `start` (0:
// the first top-level chunk), stepping by each chunk's size, for at most
// count + 1 chunks.
bool ChunkReader::findTopChunk(std::uint32_t tag, TopChunk& out, std::uint32_t start) const {
    std::uint64_t at = start == 0 ? m_firstTop : start;
    for (std::uint64_t left = std::uint64_t{m_topCount} + 1; left != 0; --left) {
        std::span<const std::byte> header;
        if (!readAt(at, kTopChunkHeaderSize, header))
            return false;
        const std::uint32_t size = u32At(header, 8);
        if (u32At(header, 0) == tag) {
            out = TopChunk{static_cast<std::uint32_t>(at), tag, u32At(header, 4), size, u32At(header, 12)};
            return true;
        }
        at += size;
    }
    return false;
}

// MA 0x200610 ChunkIO::OpenChunk
bool ChunkReader::openChunk(std::uint32_t tag) {
    if (!m_open) {
        m_error = ChunkError::WrongMode;
        return false;
    }
    if (tag == 0) {
        m_error = ChunkError::InvalidArgument;
        return false;
    }
    TopChunk found;
    bool ok = false;
    if (m_hasDirectory) {
        if (const TopChunk* entry = findDirectoryEntry(tag)) {
            found = *entry;
            ok = true;
        } else if (m_dirCount == m_dir.size() && m_dir.size() < m_topCount && !m_dir.empty()) {
            // A full directory that lists fewer chunks than the header counts:
            // scan on from the last listed chunk. The original starts 16 bytes
            // before that chunk's end (offset + size - 16); kept as found,
            // since no retail file exercises it.
            const TopChunk& last = m_dir.back();
            ok = findTopChunk(tag, found, last.size - 0x10 + last.offset);
        }
    } else {
        ok = findTopChunk(tag, found, 0);
    }
    m_cursor = 0;
    m_childData = 0;
    m_childTag = 0;
    m_childSize = 0;
    m_top = ok ? found : TopChunk{};
    return ok;
}

// MA 0x2003a0 ChunkIO::FindChunk
bool ChunkReader::findChunk(std::uint32_t tag, bool fromStart) {
    if (!m_open) {
        m_error = ChunkError::WrongMode;
        return false;
    }
    if (tag == 0) {
        m_error = ChunkError::InvalidArgument;
        return false;
    }
    if (m_top.offset == 0 || (!fromStart && m_cursor == 0)) {
        m_error = ChunkError::NoChunkOpen;
        return false;
    }
    if (m_top.childCount == 0) {
        m_error = ChunkError::NoChildren;
        return false;
    }
    const std::uint64_t end = std::uint64_t{m_top.offset} + m_top.size;
    m_childTag = 0;
    m_childSize = 0;
    m_childData = 0;
    std::uint64_t at = fromStart ? std::uint64_t{m_top.offset} + kTopChunkHeaderSize : m_cursor;
    while (at < end) {
        std::span<const std::byte> header;
        if (!readAt(at, kChildChunkHeaderSize, header)) {
            m_error = ChunkError::ReadFailed;
            return false;
        }
        const std::uint32_t childTag = u32At(header, 0);
        const std::uint32_t childSize = u32At(header, 4);
        if (childSize == 0) {
            // OpenMA: the original reads the same header again forever on a
            // child of size 0; such data is rejected instead. (Sizes 1..7
            // step on as the original does; reading such a child fails.)
            m_error = ChunkError::ReadFailed;
            return false;
        }
        const std::uint64_t data = at + kChildChunkHeaderSize;
        at += childSize;
        m_cursor = static_cast<std::uint32_t>(std::min<std::uint64_t>(at, 0xFFFFFFFFu));
        if (childTag == tag) {
            m_childData = static_cast<std::uint32_t>(data);
            m_childTag = childTag;
            m_childSize = childSize;
            return true;
        }
    }
    return false;
}

// MA 0x2004f0 ChunkIO::ReadChunkData
std::optional<std::span<const std::byte>> ChunkReader::chunkData() {
    if (!m_open) {
        m_error = ChunkError::WrongMode;
        return std::nullopt;
    }
    if (m_top.offset == 0 || m_childSize == 0 || m_childData == 0) {
        m_error = ChunkError::NoChunkOpen;
        return std::nullopt;
    }
    if (m_top.childCount == 0) {
        m_error = ChunkError::NoChildren;
        return std::nullopt;
    }
    // A child smaller than its own header asks for a negative length, which
    // the original's stream read cannot deliver.
    std::span<const std::byte> payload;
    if (m_childSize < kChildChunkHeaderSize ||
        !readAt(m_childData, m_childSize - kChildChunkHeaderSize, payload)) {
        m_error = ChunkError::ReadFailed;
        return std::nullopt;
    }
    return payload;
}

// MA 0x2005b0 ChunkIO::GetChunkDataSize
std::optional<std::uint32_t> ChunkReader::chunkDataSize() {
    if (!m_open) {
        m_error = ChunkError::WrongMode;
        return std::nullopt;
    }
    if (m_top.offset == 0) {
        m_error = ChunkError::NoTopChunk;
        return std::nullopt;
    }
    return m_childSize - static_cast<std::uint32_t>(kChildChunkHeaderSize);
}

// --- ChunkWriter -------------------------------------------------------------

ChunkWriter::ChunkWriter() {
    // AttachStream in write mode seeks past the header, written last.
    m_out.resize(kChunkFileHeaderSize);
}

// MA 0x200120: rewrites the open top chunk's header with its final size and
// child count.
void ChunkWriter::endTopChunk() {
    if (!m_inTop)
        return;
    putU32(m_out, m_topOffset, m_topTag);
    putU32(m_out, m_topOffset + 4, 0);
    putU32(m_out, m_topOffset + 8, m_topSize);
    putU32(m_out, m_topOffset + 12, m_topChildren);
    m_inTop = false;
}

// MA 0x200230 ChunkIO::WriteChunk (and 0x2001d0, the start of a top chunk)
bool ChunkWriter::writeChunk(std::uint32_t topTag, std::uint32_t tag, std::span<const std::byte> data) {
    if (topTag == 0 || tag == 0 || data.empty())
        return false;
    if (m_inTop && topTag != m_topTag)
        endTopChunk();
    if (!m_inTop) {
        m_inTop = true;
        m_topOffset = m_out.size();
        m_topTag = topTag;
        m_topSize = static_cast<std::uint32_t>(kTopChunkHeaderSize);
        m_topChildren = 0;
        m_out.resize(m_out.size() + kTopChunkHeaderSize);
        ++m_topCount;
    }
    const auto childSize = static_cast<std::uint32_t>(data.size() + kChildChunkHeaderSize);
    m_topSize += childSize;
    ++m_topChildren;
    appendU32(m_out, tag);
    appendU32(m_out, childSize);
    m_out.insert(m_out.end(), data.begin(), data.end());
    return true;
}

// MA 0x200c80 ChunkIO::Close + 0x200900 ChunkIO::WriteHeader
std::vector<std::byte> ChunkWriter::finish() {
    endTopChunk();
    putU32(m_out, 0x00, kChunkFileVersion);
    putU32(m_out, 0x04, kChunkFileMagic);
    putU32(m_out, 0x08, static_cast<std::uint32_t>(m_out.size()));
    putU32(m_out, 0x0c, m_topCount);
    putU32(m_out, 0x10, 0);
    putU32(m_out, 0x14, m_word14);
    putU32(m_out, 0x18, 0);
    putU32(m_out, 0x1c, 0);
    return std::move(m_out);
}

// --- listChunks --------------------------------------------------------------

std::optional<std::vector<TopChunkInfo>> listChunks(std::span<const std::byte> data, std::string* error) {
    ChunkReader reader;
    if (!reader.open(data, error))
        return std::nullopt;
    std::uint64_t at = kChunkFileHeaderSize;
    if (reader.hasDirectory()) {
        // The directory blob sits between the header and the first chunk.
        at += loadLE<std::uint32_t>(data.data() + kChunkFileHeaderSize);
    }
    std::vector<TopChunkInfo> tops;
    for (std::uint64_t left = std::uint64_t{reader.topChunkCount()} + 1; left != 0 && at < data.size();
         --left) {
        if (data.size() - at < kTopChunkHeaderSize) {
            setError(error, std::format("chunk file: truncated top-level chunk header at {:#x}", at));
            return std::nullopt;
        }
        TopChunkInfo top;
        const std::byte* h = data.data() + at;
        top.chunk =
            TopChunk{static_cast<std::uint32_t>(at), loadLE<std::uint32_t>(h), loadLE<std::uint32_t>(h + 4),
                     loadLE<std::uint32_t>(h + 8), loadLE<std::uint32_t>(h + 12)};
        const std::uint64_t end = at + top.chunk.size;
        if (top.chunk.size < kTopChunkHeaderSize || end > data.size()) {
            setError(error, std::format("chunk file: chunk '{}' at {:#x} has size {} beyond the data",
                                        fourccName(top.chunk.tag), at, top.chunk.size));
            return std::nullopt;
        }
        for (std::uint64_t c = at + kTopChunkHeaderSize; c < end;) {
            if (end - c < kChildChunkHeaderSize) {
                setError(error, std::format("chunk file: truncated child header at {:#x}", c));
                return std::nullopt;
            }
            const std::uint32_t tag = loadLE<std::uint32_t>(data.data() + c);
            const std::uint32_t size = loadLE<std::uint32_t>(data.data() + c + 4);
            if (size < kChildChunkHeaderSize || size > end - c) {
                setError(error, std::format("chunk file: child '{}' at {:#x} has size {} beyond its parent",
                                            fourccName(tag), c, size));
                return std::nullopt;
            }
            top.children.push_back(ChunkInfo{tag, static_cast<std::uint32_t>(c), size});
            c += size;
        }
        tops.push_back(std::move(top));
        at = end;
    }
    return tops;
}

} // namespace ma::fmt
