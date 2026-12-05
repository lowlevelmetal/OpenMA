#include "vfs/PackedMgf.h"

#include "core/Crc32.h"
#include "core/Log.h"

#include <miniz.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <format>

namespace ma::vfs {
namespace {

void setError(std::string* error, std::string msg) {
    if (error)
        *error = std::move(msg);
}

} // namespace

bool PackedMgf::isPacked(std::span<const std::byte> head) {
    return head.size() >= 8 && loadLE<std::uint32_t>(head.data() + 4) == kMagic;
}

std::shared_ptr<PackedMgf> PackedMgf::open(std::shared_ptr<const RandomAccessFile> file, std::string* error) {
    if (!file || file->size() < kHeaderSize) {
        setError(error, "too small for a packed archive header");
        return nullptr;
    }
    std::array<std::byte, kHeaderSize> raw{};
    if (!file->readExact(0, raw)) {
        setError(error, "cannot read the packed archive header");
        return nullptr;
    }
    std::shared_ptr<PackedMgf> p(new PackedMgf());
    Header& h = p->m_header;
    h.crc = loadLE<std::uint32_t>(raw.data() + 0x00);
    h.magic = loadLE<std::uint32_t>(raw.data() + 0x04);
    h.blockCount = loadLE<std::uint32_t>(raw.data() + 0x08);
    h.unpackedSize = loadLE<std::uint32_t>(raw.data() + 0x0C);
    h.maxPackedBlock = loadLE<std::uint32_t>(raw.data() + 0x10);
    h.blockSize = loadLE<std::uint32_t>(raw.data() + 0x14);
    h.tableBytes = loadLE<std::uint32_t>(raw.data() + 0x18);
    h.reserved = loadLE<std::uint32_t>(raw.data() + 0x1C);
    if (h.magic != kMagic) {
        setError(error, std::format("not a packed archive (0x{:08X} at +4)", h.magic));
        return nullptr;
    }
    // OpenMA: the table's two sizes must agree, and it must fit in the
    // original's first 128 KiB read.
    if (std::uint64_t(h.blockCount) * kBlockEntrySize != h.tableBytes ||
        std::uint64_t(kHeaderSize) + h.tableBytes > std::min<std::uint64_t>(kBufferSize, file->size())) {
        setError(error, std::format("bad block table ({} blocks in {} bytes)", h.blockCount, h.tableBytes));
        return nullptr;
    }
    std::vector<std::byte> table(h.tableBytes);
    if (!file->readExact(kHeaderSize, table)) {
        setError(error, "cannot read the block table");
        return nullptr;
    }
    // MA 0x0002d2c0 Zip::ParsePackedHeader: the CRC runs over the rest of
    // the header and then the table.
    std::uint32_t crc = crc32::update(std::span<const std::byte>(raw).subspan(4));
    crc = crc32::update(table, crc);
    if (crc != h.crc) {
        setError(error, std::format("header CRC mismatch (stored 0x{:08x}, computed 0x{:08x})", h.crc, crc));
        return nullptr;
    }
    // OpenMA: bounds the decoded blocks kept in memory.
    if (h.blockSize == 0 || h.blockSize > kBufferSize) {
        setError(error, std::format("unsupported block size 0x{:x}", h.blockSize));
        return nullptr;
    }
    const std::uint64_t needed = (std::uint64_t(h.unpackedSize) + h.blockSize - 1) / h.blockSize;
    if (needed != h.blockCount) {
        setError(error, std::format("{} blocks cannot hold {} bytes in blocks of {}", h.blockCount,
                                    h.unpackedSize, h.blockSize));
        return nullptr;
    }
    p->m_blocks.resize(h.blockCount);
    p->m_streamOffsets.resize(h.blockCount);
    std::uint64_t at = h.blockCount ? loadLE<std::uint32_t>(table.data()) : 0;
    for (std::uint32_t i = 0; i < h.blockCount; ++i) {
        Block& b = p->m_blocks[i];
        const std::byte* e = table.data() + std::size_t(i) * kBlockEntrySize;
        b.offset = loadLE<std::uint32_t>(e);
        b.packedSize = loadLE<std::uint32_t>(e + 4);
        b.crc = loadLE<std::uint32_t>(e + 8);
        if (b.packedSize == 0 || b.packedSize > kBufferSize || at + b.packedSize > file->size()) {
            setError(error, std::format("block {} ({} bytes at 0x{:x}) does not fit", i, b.packedSize, at));
            return nullptr;
        }
        p->m_streamOffsets[i] = at;
        at += b.packedSize;
    }
    p->m_file = std::move(file);
    return p;
}

std::uint32_t PackedMgf::blockUnpackedSize(std::size_t index) const {
    if (index + 1 < m_blocks.size())
        return m_header.blockSize;
    return m_header.unpackedSize - static_cast<std::uint32_t>(index) * m_header.blockSize;
}

bool PackedMgf::decodeBlock(std::size_t index, std::vector<std::byte>& out, std::string* error) const {
    if (index >= m_blocks.size()) {
        setError(error, std::format("no block {}", index));
        return false;
    }
    const Block& b = m_blocks[index];
    std::vector<std::byte> packed(b.packedSize);
    if (!m_file->readExact(m_streamOffsets[index], packed)) {
        setError(error, std::format("cannot read block {}", index));
        return false;
    }
    // MA 0x00029190 FileCopy::DecompressAndWrite: the CRC of the packed bytes
    // first, then zlib's uncompress into a buffer of blockSize bytes.
    if (const std::uint32_t crc = crc32::update(packed); crc != b.crc) {
        setError(error, std::format("block {} CRC mismatch (stored 0x{:08x}, computed 0x{:08x})", index,
                                    b.crc, crc));
        return false;
    }
    out.resize(m_header.blockSize);
    const std::size_t got = tinfl_decompress_mem_to_mem(out.data(), out.size(), packed.data(), packed.size(),
                                                        TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (got == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED) {
        setError(error, std::format("block {} does not inflate", index));
        return false;
    }
    // OpenMA: the original writes whatever each block inflates to one after
    // another; reading a block by its index needs every block at its size.
    if (got != blockUnpackedSize(index)) {
        setError(error,
                 std::format("block {} inflates to {} bytes, not {}", index, got, blockUnpackedSize(index)));
        return false;
    }
    out.resize(got);
    return true;
}

std::shared_ptr<const std::vector<std::byte>> PackedMgf::block(std::size_t index) const {
    {
        const std::lock_guard lock(m_mutex);
        for (auto it = m_cache.begin(); it != m_cache.end(); ++it) {
            if (it->first == index) {
                m_cache.splice(m_cache.begin(), m_cache, it);
                return m_cache.front().second;
            }
        }
    }
    auto data = std::make_shared<std::vector<std::byte>>();
    std::string error;
    if (!decodeBlock(index, *data, &error)) {
        log::warn("vfs: packed archive: {}", error);
        return nullptr;
    }
    const std::lock_guard lock(m_mutex);
    m_cache.emplace_front(index, data);
    if (m_cache.size() > kCachedBlocks)
        m_cache.pop_back();
    return data;
}

std::size_t PackedMgf::readAt(std::uint64_t offset, std::span<std::byte> out) const {
    std::size_t done = 0;
    while (done < out.size() && offset + done < m_header.unpackedSize) {
        const std::uint64_t at = offset + done;
        const std::size_t index = static_cast<std::size_t>(at / m_header.blockSize);
        const auto data = block(index);
        if (!data)
            break;
        const std::size_t inBlock = static_cast<std::size_t>(at % m_header.blockSize);
        const std::size_t n = std::min(out.size() - done, data->size() - inBlock);
        std::memcpy(out.data() + done, data->data() + inBlock, n);
        done += n;
    }
    return done;
}

bool PackedMgf::verify(std::string* error) const {
    std::uint32_t maxPacked = 0;
    std::vector<std::byte> out;
    for (std::size_t i = 0; i < m_blocks.size(); ++i) {
        if (m_blocks[i].offset != m_streamOffsets[i]) {
            setError(error, std::format("block {}: table offset 0x{:x}, stream offset 0x{:x}", i,
                                        m_blocks[i].offset, m_streamOffsets[i]));
            return false;
        }
        if (!decodeBlock(i, out, error))
            return false;
        maxPacked = std::max(maxPacked, m_blocks[i].packedSize);
    }
    if (maxPacked != m_header.maxPackedBlock) {
        setError(error, std::format("maxPackedBlock is {}, the largest block {}", m_header.maxPackedBlock,
                                    maxPacked));
        return false;
    }
    // After the last block: zeros up to the end of the file.
    const std::uint64_t end = m_blocks.empty() ? kHeaderSize + m_header.tableBytes
                                               : m_streamOffsets.back() + m_blocks.back().packedSize;
    std::vector<std::byte> tail(static_cast<std::size_t>(m_file->size() - std::min(end, m_file->size())));
    if (!m_file->readExact(end, tail)) {
        setError(error, "cannot read the padding after the last block");
        return false;
    }
    if (std::ranges::any_of(tail, [](std::byte b) { return b != std::byte{0}; })) {
        setError(error, "non-zero bytes after the last block");
        return false;
    }
    return true;
}

} // namespace ma::vfs
