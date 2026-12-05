#include "engine/sound/WaveFile.h"

#include "core/File.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <array>

namespace ma::engine {

namespace {

std::uint32_t readU32(const std::byte* p) {
    return loadLE<std::uint32_t>(p);
}

} // namespace

// MA 0x000332a0 WaveFile::Close
void WaveFile::close() {
    // The original's Close is StreamIO::Close on the stream, which drops the
    // reference Open added (StreamIO::AddRef, MA 0x000243f0); the stream
    // stays open for whoever opened it. The vfs module keeps no reference
    // count, so the port just lets the stream go.
    m_stream = nullptr;
}

// MA 0x000332b0 WaveFile::GetFormatTag
std::int32_t WaveFile::formatTag() const {
    if (!m_stream)
        return -1;
    return m_format.formatTag;
}

// MA 0x000332c0 WaveFile::GetFormat
bool WaveFile::getFormat(audio::WaveFormat* out) const {
    if (!m_stream || !out)
        return false;
    *out = m_format;
    return true;
}

// MA 0x00033300 WaveFile::FindChunk
bool WaveFile::findChunk(std::uint32_t id, ChunkHeader* header) {
    m_stream->seek(static_cast<std::int32_t>(m_riffStart), vfs::StreamIO::Origin::Begin);
    while (true) {
        std::array<std::byte, 8> bytes{};
        if (m_stream->read(bytes) < 8)
            return false;
        header->id = readU32(bytes.data());
        header->size = readU32(bytes.data() + 4);
        if (header->id == id)
            return true;
        m_stream->seek(static_cast<std::int32_t>(header->size), vfs::StreamIO::Origin::Current);
    }
}

// MA 0x00033360 WaveFile::Open
bool WaveFile::open(vfs::StreamIO* stream) {
    bool ok = false;
    const std::uint32_t start = stream->tell();
    std::array<std::byte, 12> riff{};
    if (stream->read(riff) == 12 && readU32(riff.data()) == kRiff && readU32(riff.data() + 8) == kWave) {
        m_riffStart = stream->tell();
        m_stream = stream;
        ChunkHeader header;
        if (findChunk(kFmt, &header)) {
            std::array<std::byte, audio::WaveFormat::kSize> fmt{};
            if (stream->read(fmt) == fmt.size()) {
                m_format = audio::WaveFormat::read(fmt.data());
                ok = true; // and StreamIO::AddRef (see close)
            }
        }
    }
    stream->seek(static_cast<std::int32_t>(start), vfs::StreamIO::Origin::Begin);
    return ok;
}

// MA 0x00033400 WaveFile::ReadLoop: the smpl chunk's 0x24-byte header, then,
// when it counts a loop, the first 0x18-byte loop (start at +8, end at +0xc,
// play count at +0x14).
bool WaveFile::readLoop(std::uint32_t* start, std::uint32_t* end, std::uint32_t* playCount) {
    ChunkHeader header;
    if (!findChunk(kSmpl, &header))
        return false;
    std::array<std::byte, 0x24> sampler{};
    m_stream->read(sampler);
    if (readU32(sampler.data() + 0x1c) == 0)
        return false;
    std::array<std::byte, 0x18> loop{};
    m_stream->read(loop);
    *start = readU32(loop.data() + 0x08);
    *end = readU32(loop.data() + 0x0c);
    *playCount = readU32(loop.data() + 0x14);
    return true;
}

// MA 0x00033480 WaveFile::FindData
bool WaveFile::findData() {
    if (m_dataOffset == 0) {
        ChunkHeader header;
        if (findChunk(kData, &header)) {
            m_dataSize = header.size;
            m_dataOffset = m_stream->tell();
        }
        if (m_dataOffset == 0)
            return false;
    }
    return m_dataSize != 0;
}

// MA 0x000334d0 WaveFile::GetDataSize
bool WaveFile::getDataSize(std::uint32_t* size) {
    if (m_dataOffset == 0) {
        ChunkHeader header;
        if (findChunk(kData, &header)) {
            m_dataSize = header.size;
            m_dataOffset = m_stream->tell();
        }
        if (m_dataOffset == 0)
            return false;
    }
    *size = m_dataSize;
    return true;
}

// MA 0x00033530 WaveFile::ReadData
bool WaveFile::readData(std::span<std::byte> out) {
    if (out.data() == nullptr)
        return false;
    findData();
    if (m_dataOffset == 0)
        return false;
    // The read's result is not checked (all or nothing in the stream).
    m_stream->read(out.first(std::min<std::size_t>(out.size(), m_dataSize)));
    return true;
}

} // namespace ma::engine
