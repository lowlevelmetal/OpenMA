#include "video/YuvFrame.h"

#include <algorithm>
#include <cstddef>

namespace ma::video {

void YuvFrame::setBlack(int w, int h, ColorRange r, bool alpha) {
    width = w;
    height = h;
    chromaWidth = (w + 1) / 2;
    chromaHeight = (h + 1) / 2;
    range = r;
    const auto luma = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    const auto chroma = static_cast<std::size_t>(chromaWidth) * static_cast<std::size_t>(chromaHeight);
    y.assign(luma, r == ColorRange::Limited ? 16 : 0);
    u.assign(chroma, 128);
    v.assign(chroma, 128);
    if (alpha)
        a.assign(luma, 255);
    else
        a.clear();
}

namespace {

std::uint8_t clip8(int v) {
    return static_cast<std::uint8_t>(std::clamp(v, 0, 255));
}

// One chroma row interpolated vertically for luma row `y`, in 1/4 units:
// luma row y sits at chroma row y/2 - 0.25, so even rows weigh (row - 1,
// row) as 1:3 and odd rows (row, row + 1) as 3:1, clamped at the edges.
void chromaRow(const std::vector<std::uint8_t>& plane, int cw, int ch, int y, std::vector<int>& out) {
    const int c = y >> 1;
    const int other = std::clamp((y & 1) ? c + 1 : c - 1, 0, ch - 1);
    const std::uint8_t* near = plane.data() + static_cast<std::size_t>(c) * static_cast<std::size_t>(cw);
    const std::uint8_t* far = plane.data() + static_cast<std::size_t>(other) * static_cast<std::size_t>(cw);
    for (int x = 0; x < cw; ++x)
        out[static_cast<std::size_t>(x)] = 3 * near[x] + far[x];
}

// Horizontal step of the same filter: output in 1/16 units.
int chromaAt(const std::vector<int>& row, int cw, int x) {
    const int c = x >> 1;
    const int other = std::clamp((x & 1) ? c + 1 : c - 1, 0, cw - 1);
    return 3 * row[static_cast<std::size_t>(c)] + row[static_cast<std::size_t>(other)];
}

} // namespace

void yuvToRgba(const YuvFrame& f, std::vector<std::uint8_t>& rgba) {
    const auto w = static_cast<std::size_t>(std::max(f.width, 0));
    const auto h = static_cast<std::size_t>(std::max(f.height, 0));
    rgba.resize(w * h * 4);
    // The chroma planes must cover the picture (a frame put together by
    // hand may say otherwise): rows and columns are read up to (size - 1) / 2.
    if (w == 0 || h == 0 || f.chromaWidth < (f.width + 1) / 2 || f.chromaHeight < (f.height + 1) / 2 ||
        f.y.size() < w * h)
        return;
    const std::size_t chromaSize =
        static_cast<std::size_t>(f.chromaWidth) * static_cast<std::size_t>(f.chromaHeight);
    if (f.u.size() < chromaSize || f.v.size() < chromaSize)
        return;
    const bool alpha = f.a.size() >= w * h;

    // BT.601 in 16.16 fixed point; chroma arrives in 1/16 units, so luma is
    // scaled by 16 too and the sum by 2^20.
    const bool limited = f.range == ColorRange::Limited;
    const int yMul = limited ? 76309 : 65536; // 255/219
    const int yOff = limited ? 16 : 0;
    const int crR = limited ? 104597 : 91881;  // 1.596 / 1.402
    const int cbG = limited ? 25675 : 22554;   // 0.392 / 0.344
    const int crG = limited ? 53280 : 46802;   // 0.813 / 0.714
    const int cbB = limited ? 132202 : 116130; // 2.017 / 1.772
    constexpr int kRound = 1 << 19;

    std::vector<int> rowU(static_cast<std::size_t>(f.chromaWidth)),
        rowV(static_cast<std::size_t>(f.chromaWidth));
    for (std::size_t y = 0; y < h; ++y) {
        chromaRow(f.u, f.chromaWidth, f.chromaHeight, static_cast<int>(y), rowU);
        chromaRow(f.v, f.chromaWidth, f.chromaHeight, static_cast<int>(y), rowV);
        const std::uint8_t* luma = f.y.data() + y * w;
        const std::uint8_t* alphaRow = alpha ? f.a.data() + y * w : nullptr;
        std::uint8_t* out = rgba.data() + y * w * 4;
        for (std::size_t x = 0; x < w; ++x) {
            const int cb = chromaAt(rowU, f.chromaWidth, static_cast<int>(x)) - 128 * 16;
            const int cr = chromaAt(rowV, f.chromaWidth, static_cast<int>(x)) - 128 * 16;
            const int yy = (static_cast<int>(luma[x]) - yOff) * yMul * 16;
            out[x * 4 + 0] = clip8((yy + crR * cr + kRound) >> 20);
            out[x * 4 + 1] = clip8((yy - cbG * cb - crG * cr + kRound) >> 20);
            out[x * 4 + 2] = clip8((yy + cbB * cb + kRound) >> 20);
            out[x * 4 + 3] = alphaRow ? alphaRow[x] : 255;
        }
    }
}

} // namespace ma::video
