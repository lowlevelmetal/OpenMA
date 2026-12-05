// Bink 1 video decoder (revisions 'f' to 'k'; 'b' is not supported).
//
// A C++ translation of FFmpeg n7.1's decoder (libavcodec/bink.c, binkdsp.c,
// binkdata.h), keeping its operation order and integer arithmetic so the
// output is bit-identical. Original notices are in BinkVideo.cpp; FFmpeg's
// files are LGPL-2.1-or-later, distributed here under GPL-3.0-or-later as the
// LGPL permits (packaging/licenses/ffmpeg.txt). See docs/formats/bink.md.
#pragma once

#include "video/YuvFrame.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace ma::video {

class BinkVideoDecoder {
public:
    BinkVideoDecoder();
    ~BinkVideoDecoder();
    BinkVideoDecoder(const BinkVideoDecoder&) = delete;
    BinkVideoDecoder& operator=(const BinkVideoDecoder&) = delete;

    // `fourcc` and `videoFlags` as BinkFile gives them.
    bool init(std::uint32_t fourcc, std::uint32_t videoFlags, int width, int height,
              std::string* error = nullptr);

    // Decodes one video packet. On failure the previous picture stays the
    // reference and the current one (picture()) is unchanged, as FFmpeg drops
    // the frame.
    bool decode(std::span<const std::byte> packet, std::string* error = nullptr);

    // Forgets the frame count (FFmpeg's flush); the reference picture stays.
    void flush();

    // True once a frame has been decoded.
    bool hasPicture() const;
    // The last decoded picture (cropped to the picture size); a black one
    // before the first decode.
    void picture(YuvFrame& out) const;

    int width() const;
    int height() const;
    bool hasAlpha() const;
    ColorRange range() const;

    // Direct access to the last picture's planes (0 Y, 1 Cb, 2 Cr, 3 alpha)
    // in the decoder's padded layout, valid until the next decode().
    struct PlaneView {
        const std::uint8_t* data = nullptr;
        int stride = 0;
        int width = 0, height = 0; // the visible part
    };
    PlaneView plane(int index) const;

private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

} // namespace ma::video
