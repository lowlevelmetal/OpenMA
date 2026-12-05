// Bink demuxer: a C++ translation of FFmpeg n7.1 libavformat/bink.c.
//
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

#include "video/BinkFile.h"

#include <algorithm>
#include <format>

namespace ma::video {
namespace {

// BINK_MAX_AUDIO_TRACKS, BINK_MAX_WIDTH, BINK_MAX_HEIGHT and the frame count
// limit of bink.c (the size limits are those of its probe function).
constexpr std::uint32_t kMaxAudioTracks = 256;
constexpr std::uint32_t kMaxWidth = 7680;
constexpr std::uint32_t kMaxHeight = 4800;
constexpr std::uint32_t kMaxFrames = 1000000;

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

std::uint32_t u32At(std::span<const std::byte> d, std::size_t at) {
    return loadLE<std::uint32_t>(d.data() + at);
}

// The revisions FFmpeg's probe accepts for Bink 1 ('BIK' + one of these).
bool knownRevision(char r) {
    return r == 'b' || r == 'f' || r == 'g' || r == 'h' || r == 'i' || r == 'k';
}

} // namespace

std::optional<std::size_t> BinkFile::headerSize(std::span<const std::byte> start, std::string* error) {
    if (start.size() < kFixedHeaderSize) {
        fail(error, "file too small for a Bink header");
        return std::nullopt;
    }
    const std::uint32_t fourcc = u32At(start, 0);
    if ((fourcc & 0xFFFFFF) != 0x4B4942) { // "BIK"
        fail(error, (fourcc & 0xFFFFFF) == 0x32424B ? "Bink 2 is not supported" : "not a Bink file");
        return std::nullopt;
    }
    const char revision = static_cast<char>(fourcc >> 24);
    if (!knownRevision(revision)) {
        fail(error, std::format("unknown Bink revision '{}'", revision));
        return std::nullopt;
    }
    const std::uint32_t frames = u32At(start, 8);
    const std::uint32_t tracks = u32At(start, 40);
    if (frames > kMaxFrames) {
        fail(error, "invalid header: more than 1000000 frames");
        return std::nullopt;
    }
    if (tracks > kMaxAudioTracks) {
        fail(error, std::format("invalid header: more than 256 audio tracks ({})", tracks));
        return std::nullopt;
    }
    std::size_t size = kFixedHeaderSize;
    if (revision == 'k')
        size += 4; // "unknown new field"
    size += static_cast<std::size_t>(tracks) * 12;
    size += static_cast<std::size_t>(std::max<std::uint32_t>(frames, 1)) * 4;
    return size;
}

std::optional<BinkFile> BinkFile::parse(std::span<const std::byte> data, std::string* error) {
    const auto need = headerSize(data, error);
    if (!need)
        return std::nullopt;
    if (data.size() < *need) {
        fail(error, "file too small for its frame index");
        return std::nullopt;
    }
    BinkFile f;
    f.m_fourcc = u32At(data, 0);
    f.m_fileSize = u32At(data, 4) + 8u;
    const std::uint32_t frames = u32At(data, 8);
    f.m_largestFrame = u32At(data, 12);
    if (f.m_largestFrame > f.m_fileSize) {
        fail(error, "invalid header: largest frame size greater than file size");
        return std::nullopt;
    }
    // u32 at 16: skipped by FFmpeg.
    f.m_width = u32At(data, 20);
    f.m_height = u32At(data, 24);
    if (f.m_width == 0 || f.m_width > kMaxWidth || f.m_height == 0 || f.m_height > kMaxHeight) {
        fail(error, std::format("invalid picture size {}x{}", f.m_width, f.m_height));
        return std::nullopt;
    }
    f.m_fpsNum = u32At(data, 28);
    f.m_fpsDen = u32At(data, 32);
    if (f.m_fpsNum == 0 || f.m_fpsDen == 0) {
        fail(error, std::format("invalid header: invalid fps ({}/{})", f.m_fpsNum, f.m_fpsDen));
        return std::nullopt;
    }
    f.m_videoFlags = u32At(data, 36);
    const std::uint32_t trackCount = u32At(data, 40);
    std::size_t at = kFixedHeaderSize;
    if (f.revision() == 'k')
        at += 4;

    if (trackCount) {
        f.m_tracks.resize(trackCount);
        for (auto& t : f.m_tracks) {
            t.maxDecodedSize = u32At(data, at);
            at += 4;
        }
        for (auto& t : f.m_tracks) {
            t.sampleRate = loadLE<std::uint16_t>(data.data() + at);
            t.flags = loadLE<std::uint16_t>(data.data() + at + 2);
            at += 4;
        }
        for (auto& t : f.m_tracks) {
            t.id = u32At(data, at);
            at += 4;
        }
    }

    // Frame index: each entry is a file offset whose bit 0 marks the frame as
    // a keyframe; the first frame always is one and the last one ends at the
    // file size the header gives.
    std::uint32_t nextPos = u32At(data, at);
    at += 4;
    bool nextKeyframe = true;
    f.m_frames.reserve(frames);
    for (std::uint32_t i = 0; i < frames; ++i) {
        std::uint32_t pos = nextPos;
        const bool keyframe = nextKeyframe;
        if (i == frames - 1) {
            nextPos = f.m_fileSize;
            nextKeyframe = false;
        } else {
            nextPos = u32At(data, at);
            at += 4;
            nextKeyframe = (nextPos & 1) != 0;
        }
        pos &= ~1u;
        nextPos &= ~1u;
        if (nextPos <= pos) {
            fail(error, "invalid frame index table");
            return std::nullopt;
        }
        f.m_frames.push_back({pos, nextPos - pos, keyframe});
    }
    return f;
}

std::optional<BinkFile> BinkFile::read(const RandomAccessFile& file, std::string* error) {
    std::vector<std::byte> start(kFixedHeaderSize);
    if (!file.readExact(0, start)) {
        fail(error, "file too small for a Bink header");
        return std::nullopt;
    }
    const auto need = headerSize(start, error);
    if (!need)
        return std::nullopt;
    std::vector<std::byte> header(*need);
    if (!file.readExact(0, header)) {
        fail(error, "file too small for its frame index");
        return std::nullopt;
    }
    return parse(header, error);
}

std::uint32_t BinkFile::keyframeAtOrBefore(std::uint32_t frame) const {
    if (m_frames.empty())
        return 0;
    frame = std::min<std::uint32_t>(frame, frameCount() - 1);
    while (frame > 0 && !m_frames[frame].keyframe)
        --frame;
    return frame;
}

bool BinkFile::readFrame(const RandomAccessFile& file, std::uint32_t index, std::vector<std::byte>& out,
                         std::string* error) const {
    if (index >= frameCount())
        return fail(error, std::format("frame {} out of range", index));
    const BinkFrameEntry& e = m_frames[index];
    // A damaged header (its file size) or index can make a frame end far
    // past the file: refuse it before allocating its size.
    const std::uint64_t fileSize = file.size();
    if (e.offset > fileSize || e.size > fileSize - e.offset) {
        out.clear();
        return fail(error, std::format("frame {}: {} bytes at {} run past the end of the file ({} bytes)",
                                       index, e.size, e.offset, fileSize));
    }
    out.resize(e.size);
    const std::size_t got = file.readAt(e.offset, out);
    if (got != out.size()) {
        out.resize(got);
        return fail(error, std::format("frame {}: short read ({} of {} bytes)", index, got, e.size));
    }
    return true;
}

bool BinkFile::splitFrame(std::span<const std::byte> frame, BinkFramePackets& out, std::string* error) const {
    out.audio.assign(m_tracks.size(), {});
    out.video = {};
    std::size_t at = 0;
    std::uint64_t remain = frame.size();
    for (std::size_t t = 0; t < m_tracks.size(); ++t) {
        if (remain < 4)
            return fail(error, "audio size field past the end of the frame");
        const std::uint32_t audioSize = loadLE<std::uint32_t>(frame.data() + at);
        if (audioSize + 4ull > remain)
            return fail(error, std::format("audio size in header ({}) > size of packet left ({})", audioSize,
                                           remain));
        remain -= 4ull + audioSize;
        at += 4;
        if (audioSize >= 4)
            out.audio[t] = frame.subspan(at, audioSize);
        at += audioSize;
    }
    out.video = frame.subspan(at);
    return true;
}

std::uint32_t binkAudioPacketSamples(std::span<const std::byte> packet, int channels) {
    if (packet.size() < 4 || channels <= 0)
        return 0;
    return loadLE<std::uint32_t>(packet.data()) / (2u * static_cast<std::uint32_t>(channels));
}

} // namespace ma::video
