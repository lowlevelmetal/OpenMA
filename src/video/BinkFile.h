// Bink 1 container: header, audio track table, frame index, and the split
// of a frame into its audio packets and video packet.
//
// Translated from FFmpeg n7.1 (libavformat/bink.c; the packet size check is
// n9.1's, which rejects the same files without an unsigned wrap-around).
// Original notice:
//
//   Bink demuxer
//   Copyright (c) 2008-2010 Peter Ross (pross@xvid.org)
//   Copyright (c) 2009 Daniel Verkamp (daniel@drv.nu)
//
//   This file is part of FFmpeg.
//
//   FFmpeg is free software; you can redistribute it and/or
//   modify it under the terms of the GNU Lesser General Public
//   License as published by the Free Software Foundation; either
//   version 2.1 of the License, or (at your option) any later version.
//
//   FFmpeg is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
//   Lesser General Public License for more details.
//
//   You should have received a copy of the GNU Lesser General Public
//   License along with FFmpeg; if not, write to the Free Software
//   Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
//
// As permitted by LGPL-2.1 section 3, OpenMA distributes this translation
// under the terms of the GNU General Public License version 3 or later
// (packaging/licenses/ffmpeg.txt).
// The format is described in docs/formats/bink.md.
#pragma once

#include "core/File.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::video {

// Audio track flags (the high half of each track's {rate, flags} pair).
inline constexpr std::uint16_t kBinkAudio16Bits =
    0x4000; // "prefer 16-bit output"; Bink audio is float inside
inline constexpr std::uint16_t kBinkAudioStereo = 0x2000;
inline constexpr std::uint16_t kBinkAudioUseDct = 0x1000; // DCT codec; without it the RDFT codec

// Video flags (the header's u32 at 0x28).
inline constexpr std::uint32_t kBinkVideoAlpha = 0x00100000; // an alpha plane precedes Y
inline constexpr std::uint32_t kBinkVideoGray = 0x00020000;  // no chroma is used (FFmpeg ignores it)

struct BinkAudioTrack {
    std::uint32_t id = 0;             // the header's track id
    std::uint32_t maxDecodedSize = 0; // the header's largest decoded packet, in bytes
    std::uint16_t sampleRate = 0;
    std::uint16_t flags = 0;

    int channels() const { return (flags & kBinkAudioStereo) ? 2 : 1; }
    bool usesDct() const { return (flags & kBinkAudioUseDct) != 0; }
};

struct BinkFrameEntry {
    std::uint32_t offset = 0; // file offset of the frame
    std::uint32_t size = 0;   // bytes up to the next frame (or the end of the file)
    bool keyframe = false;
};

// One frame's data cut into its parts (views into the frame's bytes).
struct BinkFramePackets {
    // One entry per audio track; empty when the track has no packet in this
    // frame (FFmpeg skips packets shorter than 4 bytes).
    std::vector<std::span<const std::byte>> audio;
    std::span<const std::byte> video;
};

class BinkFile {
public:
    // The fixed part of the header, enough to compute headerSize().
    static constexpr std::size_t kFixedHeaderSize = 44;

    // How many bytes from the start of the file parse() needs (header, track
    // tables and frame index), from the file's first kFixedHeaderSize bytes.
    static std::optional<std::size_t> headerSize(std::span<const std::byte> start,
                                                 std::string* error = nullptr);

    // Parses the header and the frame index. `data` holds at least
    // headerSize() bytes from the start of the file (the whole file is fine).
    static std::optional<BinkFile> parse(std::span<const std::byte> data, std::string* error = nullptr);

    // Reads what parse() needs from `file` and parses it.
    static std::optional<BinkFile> read(const RandomAccessFile& file, std::string* error = nullptr);

    std::uint32_t fourcc() const { return m_fourcc; } // 'BIKi' as read little-endian
    char revision() const { return static_cast<char>(m_fourcc >> 24); }
    std::uint32_t fileSize() const { return m_fileSize; } // the header's size field + 8
    std::uint32_t frameCount() const { return static_cast<std::uint32_t>(m_frames.size()); }
    std::uint32_t largestFrameSize() const { return m_largestFrame; }
    int width() const { return static_cast<int>(m_width); }
    int height() const { return static_cast<int>(m_height); }
    std::uint32_t fpsNumerator() const { return m_fpsNum; }
    std::uint32_t fpsDenominator() const { return m_fpsDen; }
    double fps() const { return static_cast<double>(m_fpsNum) / static_cast<double>(m_fpsDen); }
    std::uint32_t videoFlags() const { return m_videoFlags; }
    bool hasAlpha() const { return (m_videoFlags & kBinkVideoAlpha) != 0; }

    const std::vector<BinkAudioTrack>& audioTracks() const { return m_tracks; }
    const std::vector<BinkFrameEntry>& frames() const { return m_frames; }

    // The keyframe at or before `frame` (frame 0 is always one).
    std::uint32_t keyframeAtOrBefore(std::uint32_t frame) const;

    // Reads frame `index` whole into `out`. False on a short read, and
    // without allocating when the frame ends past the end of `file`.
    bool readFrame(const RandomAccessFile& file, std::uint32_t index, std::vector<std::byte>& out,
                   std::string* error = nullptr) const;

    // Cuts a frame (as readFrame() returns it) into its packets: per audio
    // track a u32 size and that many bytes, then the video packet (the rest).
    bool splitFrame(std::span<const std::byte> frame, BinkFramePackets& out,
                    std::string* error = nullptr) const;

private:
    std::uint32_t m_fourcc = 0;
    std::uint32_t m_fileSize = 0;
    std::uint32_t m_largestFrame = 0;
    std::uint32_t m_width = 0, m_height = 0;
    std::uint32_t m_fpsNum = 0, m_fpsDen = 0;
    std::uint32_t m_videoFlags = 0;
    std::vector<BinkAudioTrack> m_tracks;
    std::vector<BinkFrameEntry> m_frames;
};

// The number of samples per channel an audio packet says it decodes to
// (its first u32 is a byte count of 16-bit samples). FFmpeg times audio
// packets with it.
std::uint32_t binkAudioPacketSamples(std::span<const std::byte> packet, int channels);

} // namespace ma::video
