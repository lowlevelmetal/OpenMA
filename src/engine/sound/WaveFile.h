#pragma once

// The loose WAV reader of mgSound (MA 0x00033270-0x00033530; audio map 2.4),
// over one of the game's file streams: RIFF/WAVE, the 18 bytes of the "fmt "
// chunk, the first loop of an optional "smpl" chunk, the "data" chunk.
// Chunks are found by walking the headers from the start each time; a
// chunk's padding byte is not skipped, as the original does not.

#include "audio/WaveFormat.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace ma::vfs {
class StreamIO;
}

namespace ma::engine {

class WaveFile {
public:
    static constexpr std::uint32_t kRiff = 0x46464952; // "RIFF"
    static constexpr std::uint32_t kWave = 0x45564157; // "WAVE"
    static constexpr std::uint32_t kFmt = 0x20746d66;  // "fmt "
    static constexpr std::uint32_t kSmpl = 0x6c706d73; // "smpl"
    static constexpr std::uint32_t kData = 0x61746164; // "data"

    struct ChunkHeader {
        std::uint32_t id = 0;
        std::uint32_t size = 0;
    };

    // MA 0x00033270 WaveFile::WaveFile
    WaveFile() = default;

    // MA 0x00033360 WaveFile::Open: the RIFF/WAVE header at the stream's
    // position and the fmt chunk; the stream's position is put back.
    bool open(vfs::StreamIO* stream);
    // MA 0x000332a0 WaveFile::Close: lets the stream go (the original drops
    // the reference Open took; the stream's opener closes it).
    void close();
    // MA 0x000332b0 WaveFile::GetFormatTag (-1 when not open)
    std::int32_t formatTag() const;
    // MA 0x000332c0 WaveFile::GetFormat
    bool getFormat(audio::WaveFormat* out) const;
    // MA 0x00033300 WaveFile::FindChunk: from the first chunk, the header of
    // the first chunk with the id; the stream is left after that header.
    bool findChunk(std::uint32_t id, ChunkHeader* header);
    // MA 0x00033400 WaveFile::ReadLoop: the first loop's start, end and play
    // count from the smpl chunk, when it has a loop.
    bool readLoop(std::uint32_t* start, std::uint32_t* end, std::uint32_t* playCount);
    // MA 0x00033480 WaveFile::FindData: the data chunk found (once), and not
    // empty.
    bool findData();
    // MA 0x000334d0 WaveFile::GetDataSize
    bool getDataSize(std::uint32_t* size);
    // MA 0x00033530 WaveFile::ReadData: the data chunk's bytes from the
    // stream's current position (where finding the chunk left it) into `out`,
    // which holds at least getDataSize bytes.
    bool readData(std::span<std::byte> out);

    vfs::StreamIO* stream() const { return m_stream; }

private:
    vfs::StreamIO* m_stream = nullptr; // +0x00
    std::uint32_t m_dataSize = 0;      // +0x04
    std::uint32_t m_dataOffset = 0;    // +0x08: where the data starts (0: not found)
    std::uint32_t m_riffStart = 0;     // +0x0c: after the RIFF/WAVE header
    audio::WaveFormat m_format;        // +0x11
};

} // namespace ma::engine
