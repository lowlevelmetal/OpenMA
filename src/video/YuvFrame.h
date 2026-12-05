#pragma once

#include <cstdint>
#include <vector>

namespace ma::video {

// How the samples map to colours: Bink 1 before revision 'k' codes video
// range (Y 16..235), revision 'k' full range (as FFmpeg's decoder reports).
enum class ColorRange : std::uint8_t { Limited, Full };

// A planar YUV 4:2:0 picture, tightly packed, top row first. Chroma is
// subsampled 2x in both directions: chromaWidth = (width + 1) / 2 and
// chromaHeight = (height + 1) / 2, as FFmpeg's yuv420p.
struct YuvFrame {
    int width = 0, height = 0;
    int chromaWidth = 0, chromaHeight = 0;
    ColorRange range = ColorRange::Limited;
    std::vector<std::uint8_t> y; // width * height
    std::vector<std::uint8_t> u; // chromaWidth * chromaHeight (Cb)
    std::vector<std::uint8_t> v; // chromaWidth * chromaHeight (Cr)
    std::vector<std::uint8_t> a; // width * height, or empty without an alpha plane

    // A black picture (alpha opaque) of the given size.
    void setBlack(int w, int h, ColorRange r, bool alpha);
};

// OpenMA's conversion to RGBA8 (R in the lowest byte, top row first): the
// BT.601 matrix in the frame's range, bilinear chroma upsampling with the
// chroma samples centred between their luma pixels (MPEG-1/JPEG siting).
// The original had Bink copy the cut-scenes into a YUY2 texture (ImageType
// YUV2 in their .mgv), which the NV2A converted, and the menu background
// and mech-selection loops into X8R8G8B8 textures, converted by Bink's own
// BinkCopyToBuffer; matching either exactly is open (docs/formats/bink.md).
void yuvToRgba(const YuvFrame& frame, std::vector<std::uint8_t>& rgba);

} // namespace ma::video
