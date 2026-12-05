// Inverse DCT (DCT-III) of 32-bit floats as FFmpeg's av_tx computes it with
// its C code: a DCT-III over a complex-to-real FFT (rdft_c2r) over a
// power-of-two split-radix FFT. Bink audio's DCT codec uses it; matching
// FFmpeg's operation order makes the samples bit-identical to FFmpeg's C
// transforms (`ffmpeg -cpuflags 0`). Translated from FFmpeg n7.1
// libavutil/tx.c and tx_template.c (LGPL-2.1-or-later); the notices are in
// FloatDct.cpp and OpenMA distributes the translation under GPL-3.0-or-later
// as LGPL-2.1 section 3 permits (packaging/licenses/ffmpeg.txt).
#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace ma::video::detail {

struct ComplexF {
    float re, im;
};

class FloatDct3 {
public:
    // A DCT-III of `halfLength` * 2 points (av_tx_init(AV_TX_FLOAT_DCT, inv = 1,
    // len = halfLength)), scaled by `scale`. halfLength is a power of two
    // from 16 to 65536. False if not.
    bool init(int halfLength, float scale);

    int length() const { return m_len; } // points: 2 * halfLength

    // Transforms `src` (length() + 1 floats; it is used as scratch and
    // destroyed) into `dst` (length() floats).
    void transform(float* dst, float* src);

    // The tables (for the tests): ff_tx_dct_init's (1.5 length() floats)
    // and ff_tx_rdft_init's (8 + length() / 2 floats).
    std::span<const float> dctTable() const { return m_dctExp; }
    std::span<const float> rdftTable() const { return m_rdftExp; }

private:
    void rdftC2r(float* dst, float* src);
    void fft(float* dst, const float* src);

    int m_len = 0;                // DCT points
    std::vector<float> m_dctExp;  // ff_tx_dct_init's table
    std::vector<float> m_rdftExp; // ff_tx_rdft_init's table
    std::vector<int> m_fftMap;    // the split-radix input permutation
    std::vector<ComplexF> m_fftTmp;
};

// ff_tx_tab_<n> (n a power of two, 8 to 65536): cos(2 pi i / n) for
// i < n / 4, then 0; n / 4 + 1 floats.
std::span<const float> splitRadixCosTable(int n);

} // namespace ma::video::detail
