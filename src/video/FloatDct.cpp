// Inverse DCT of floats: a C++ translation of the C code paths FFmpeg n7.1's
// av_tx takes for a float DCT-III (libavutil/tx_template.c: ff_tx_dct_init,
// ff_tx_dctIII, ff_tx_rdft_init, ff_tx_rdft_c2r, ff_tx_fft, the split-radix
// codelets ff_tx_fft2_ns to ff_tx_fft16_ns and ff_tx_fft_sr_combine, the
// cosine tables; libavutil/tx.c: split_radix_permutation and
// ff_tx_gen_ptwo_revtab). Every float operation is done in the same order
// as there (and the build never fuses multiply-adds), so the results are
// bit-identical to FFmpeg's C transforms. The tables are computed in double
// with OpenMA's libm and rounded to float, as FFmpeg does with the C
// runtime's; test_video checks the two agree.
//
// Original copyright notices:
//
//   Copyright (c) Lynne
//
//   Power of two FFT:
//   Copyright (c) Lynne
//   Copyright (c) 2008 Loren Merritt
//   Copyright (c) 2002 Fabrice Bellard
//   Partly based on libdjbfft by D. J. Bernstein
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

#include "video/FloatDct.h"

#include "core/Libm.h"

#include <array>
#include <bit>
#include <numbers>

namespace ma::video::detail {
namespace {

constexpr double kPi = std::numbers::pi; // M_PI

// ff_tx_tab_<n>: cos(2 pi i / n) for i < n/4, then 0. Index log2(n) - 3.
struct SplitRadixTables {
    std::array<std::vector<float>, 14> tab; // n = 8 .. 65536
    SplitRadixTables() {
        for (int k = 0; k < static_cast<int>(tab.size()); ++k) {
            const int n = 8 << k;
            const double freq = 2 * kPi / n;
            auto& t = tab[static_cast<std::size_t>(k)];
            t.resize(static_cast<std::size_t>(n / 4 + 1));
            for (int i = 0; i < n / 4; i++)
                t[static_cast<std::size_t>(i)] = static_cast<float>(libm::cos(i * freq));
            t[static_cast<std::size_t>(n / 4)] = 0;
        }
    }
    const float* forLength(int n) const {
        return tab[static_cast<std::size_t>(std::countr_zero(static_cast<unsigned>(n)) - 3)].data();
    }
};

const SplitRadixTables& srTables() {
    static const SplitRadixTables tables;
    return tables;
}

// split_radix_permutation (tx.c)
int splitRadixPermutation(int i, int len, int inv) {
    len >>= 1;
    if (len <= 1)
        return i & 1;
    if (!(i & len))
        return splitRadixPermutation(i, len, inv) * 2;
    len >>= 1;
    return splitRadixPermutation(i, len, inv) * 4 + 1 - 2 * (!(i & len) ^ inv);
}

using Cplx = ComplexF;

// BF
inline void bf(float& x, float& y, float a, float b) {
    const float d = a - b;
    const float s = a + b;
    x = d;
    y = s;
}

// CMUL: (dre, dim) = (are + i aim) * (bre + i bim)
inline void cmul(float& dre, float& dim, float are, float aim, float bre, float bim) {
    const float r = are * bre - aim * bim;
    const float i = are * bim + aim * bre;
    dre = r;
    dim = i;
}

// BUTTERFLIES, with t1, t2, t5, t6 the products from the odd quarters.
inline void butterflies(Cplx& a0, Cplx& a1, Cplx& a2, Cplx& a3, float t1, float t2, float t5, float t6) {
    float t3, t4;
    const float r0 = a0.re, i0 = a0.im, r1 = a1.re, i1 = a1.im;
    bf(t3, t5, t5, t1);
    bf(a2.re, a0.re, r0, t5);
    bf(a3.im, a1.im, i1, t3);
    bf(t4, t6, t2, t6);
    bf(a3.re, a1.re, r1, t4);
    bf(a2.im, a0.im, i0, t6);
}

// TRANSFORM
inline void transformQuad(Cplx& a0, Cplx& a1, Cplx& a2, Cplx& a3, float wre, float wim) {
    float t1, t2, t5, t6;
    cmul(t1, t2, a2.re, a2.im, wre, -wim);
    cmul(t5, t6, a3.re, a3.im, wre, wim);
    butterflies(a0, a1, a2, a3, t1, t2, t5, t6);
}

// ff_tx_fft_sr_combine: z[0 .. 8 len), cosines of the 8 len point transform.
void srCombine(Cplx* z, const float* cos, int len) {
    const int o1 = 2 * len;
    const int o2 = 4 * len;
    const int o3 = 6 * len;
    const float* wim = cos + o1 - 7;
    for (int i = 0; i < len; i += 4) {
        transformQuad(z[0], z[o1 + 0], z[o2 + 0], z[o3 + 0], cos[0], wim[7]);
        transformQuad(z[2], z[o1 + 2], z[o2 + 2], z[o3 + 2], cos[2], wim[5]);
        transformQuad(z[4], z[o1 + 4], z[o2 + 4], z[o3 + 4], cos[4], wim[3]);
        transformQuad(z[6], z[o1 + 6], z[o2 + 6], z[o3 + 6], cos[6], wim[1]);

        transformQuad(z[1], z[o1 + 1], z[o2 + 1], z[o3 + 1], cos[1], wim[6]);
        transformQuad(z[3], z[o1 + 3], z[o2 + 3], z[o3 + 3], cos[3], wim[4]);
        transformQuad(z[5], z[o1 + 5], z[o2 + 5], z[o3 + 5], cos[5], wim[2]);
        transformQuad(z[7], z[o1 + 7], z[o2 + 7], z[o3 + 7], cos[7], wim[0]);

        z += 2 * 4;
        cos += 2 * 4;
        wim -= 2 * 4;
    }
}

// ff_tx_fft2_ns (in place)
void fft2(Cplx* z) {
    Cplx tmp;
    bf(tmp.re, z[0].re, z[0].re, z[1].re);
    bf(tmp.im, z[0].im, z[0].im, z[1].im);
    z[1] = tmp;
}

// ff_tx_fft4_ns, in place (every input is read before it is overwritten,
// so reading them first gives the same values).
void fft4(Cplx* z) {
    const Cplx s0 = z[0], s1 = z[1], s2 = z[2], s3 = z[3];
    float t1, t2, t3, t4, t5, t6, t7, t8;
    bf(t3, t1, s0.re, s1.re);
    bf(t8, t6, s3.re, s2.re);
    bf(z[2].re, z[0].re, t1, t6);
    bf(t4, t2, s0.im, s1.im);
    bf(t7, t5, s2.im, s3.im);
    bf(z[3].im, z[1].im, t4, t8);
    bf(z[3].re, z[1].re, t3, t7);
    bf(z[2].im, z[0].im, t2, t5);
}

// ff_tx_fft8_ns
void fft8(Cplx* z, float cos8) {
    const Cplx s4 = z[4], s5 = z[5], s6 = z[6], s7 = z[7];
    fft4(z);
    float t1, t2, t5, t6;
    bf(t1, z[5].re, s4.re, -s5.re);
    bf(t2, z[5].im, s4.im, -s5.im);
    bf(t5, z[7].re, s6.re, -s7.re);
    bf(t6, z[7].im, s6.im, -s7.im);
    butterflies(z[0], z[2], z[4], z[6], t1, t2, t5, t6);
    transformQuad(z[1], z[3], z[5], z[7], cos8, cos8);
}

// ff_tx_fft16_ns
void fft16(Cplx* z, const float* cos16, float cos8) {
    const float cos16_1 = cos16[1];
    const float cos16_2 = cos16[2];
    const float cos16_3 = cos16[3];
    fft8(z, cos8);
    fft4(z + 8);
    fft4(z + 12);
    const float t1 = z[8].re, t2 = z[8].im, t5 = z[12].re, t6 = z[12].im;
    butterflies(z[0], z[4], z[8], z[12], t1, t2, t5, t6);
    transformQuad(z[2], z[6], z[10], z[14], cos16_2, cos16_2);
    transformQuad(z[1], z[5], z[9], z[13], cos16_1, cos16_3);
    transformQuad(z[3], z[7], z[11], z[15], cos16_3, cos16_1);
}

// The ff_tx_fft<n>_ns codelets (DECL_SR_CODELET): split-radix, in place on
// permuted input.
void fftNs(int n, Cplx* z) {
    const SplitRadixTables& t = srTables();
    switch (n) {
    case 2:
        fft2(z);
        return;
    case 4:
        fft4(z);
        return;
    case 8:
        fft8(z, t.forLength(8)[1]);
        return;
    case 16:
        fft16(z, t.forLength(16), t.forLength(8)[1]);
        return;
    default:
        break;
    }
    const int n4 = n / 4;
    fftNs(n / 2, z);
    fftNs(n4, z + n4 * 2);
    fftNs(n4, z + n4 * 3);
    srCombine(z, t.forLength(n), n4 >> 1);
}

} // namespace

std::span<const float> splitRadixCosTable(int n) {
    if (n < 8 || n > 65536 || !std::has_single_bit(static_cast<unsigned>(n)))
        return {};
    return {srTables().forLength(n), static_cast<std::size_t>(n / 4 + 1)};
}

bool FloatDct3::init(int halfLength, float scale) {
    if (halfLength < 16 || halfLength > 65536 || !std::has_single_bit(static_cast<unsigned>(halfLength)))
        return false;
    (void)srTables();

    // ff_tx_dct_init (inverse): the transform has twice the points and half
    // the scale.
    const int len = halfLength * 2;
    m_len = len;
    const float rsc = static_cast<float>(static_cast<double>(scale) * 0.5);
    {
        m_dctExp.assign(static_cast<std::size_t>(len / 2 * 3), 0.0f);
        const double freq = kPi / (len * 2);
        for (int i = 0; i < len; i++)
            m_dctExp[static_cast<std::size_t>(i)] = static_cast<float>(libm::cos(i * freq) * 1);
        for (int i = 0; i < len / 2; i++)
            m_dctExp[static_cast<std::size_t>(len + i)] =
                static_cast<float>(0.5 / libm::sin((2 * i + 1) * freq));
    }

    // ff_tx_rdft_init (complex to real) of `len` points over an inverse FFT
    // of len / 2.
    {
        const double scaleD = rsc;
        const int len4 = (len + 3) / 4;
        m_rdftExp.assign(static_cast<std::size_t>(8 + 2 * len4), 0.0f);
        float* tab = m_rdftExp.data();
        const double f = 2 * kPi / len;
        const int inv = 1;
        const double m = 2 * scaleD; // inv ? 2 * scale : scale
        *tab++ = static_cast<float>(0.5 * m);
        *tab++ = static_cast<float>(0.5 * m);
        *tab++ = static_cast<float>(m);
        *tab++ = static_cast<float>(-m);
        *tab++ = static_cast<float>((0.5 - 0.0) * m);
        *tab++ = static_cast<float>((0.0 - 0.5) * m);
        *tab++ = static_cast<float>((0.5 - inv) * m);
        *tab++ = static_cast<float>(-(0.5 - inv) * m);
        for (int i = 0; i < len4; i++)
            *tab++ = static_cast<float>(libm::cos(i * f));
        for (int i = 0; i < len4; i++)
            *tab++ = static_cast<float>(libm::cos(((len - i * 4) / 4.0) * f) * 1);
    }

    // ff_tx_fft_init over ff_tx_fft<n>_ns: ff_tx_gen_ptwo_revtab's gather
    // map for an inverse transform.
    const int fftLen = len / 2;
    m_fftMap.resize(static_cast<std::size_t>(fftLen));
    for (int i = 0; i < fftLen; i++)
        m_fftMap[static_cast<std::size_t>(i)] = -splitRadixPermutation(i, fftLen, 1) & (fftLen - 1);
    m_fftTmp.resize(static_cast<std::size_t>(fftLen));
    return true;
}

// ff_tx_fft: gathers the permuted input into the work buffer and transforms
// it in place. `src` and `dst` hold complex numbers as (re, im) float pairs.
void FloatDct3::fft(float* dst, const float* src) {
    const int len = static_cast<int>(m_fftMap.size());
    for (int i = 0; i < len; i++) {
        const int k = m_fftMap[static_cast<std::size_t>(i)];
        m_fftTmp[static_cast<std::size_t>(i)] = {src[2 * k], src[2 * k + 1]};
    }
    fftNs(len, m_fftTmp.data());
    for (int i = 0; i < len; i++) {
        dst[2 * i] = m_fftTmp[static_cast<std::size_t>(i)].re;
        dst[2 * i + 1] = m_fftTmp[static_cast<std::size_t>(i)].im;
    }
}

// ff_tx_rdft_c2r: `src` (len + 1 floats, half-complex) is used in place.
void FloatDct3::rdftC2r(float* dst, float* src) {
    const int len2 = m_len >> 1;
    const int len4 = m_len >> 2;
    const float* fact = m_rdftExp.data();
    const float* tcos = fact + 8;
    const float* tsin = tcos + len4;
    // data[k] = (src[2k], src[2k + 1])
    const auto re = [src](int k) -> float& { return src[2 * k]; };
    const auto im = [src](int k) -> float& { return src[2 * k + 1]; };

    im(0) = re(len2);
    // The DC value's both components are real, but we need to change them
    // into complex values. Also, the middle of the array is special-cased.
    const float t0 = re(0);
    re(0) = t0 + im(0);
    im(0) = t0 - im(0);
    re(0) = fact[0] * re(0);
    im(0) = fact[1] * im(0);
    re(len4) = fact[2] * re(len4);
    im(len4) = fact[3] * im(len4);

    for (int i = 1; i < len4; i++) {
        // Separate even and odd FFTs
        const float t0re = fact[4] * (re(i) + re(len2 - i));
        const float t0im = fact[5] * (im(i) - im(len2 - i));
        const float t1re = fact[6] * (im(i) + im(len2 - i));
        const float t1im = fact[7] * (re(i) - re(len2 - i));
        // Apply twiddle factors to the odd FFT and add to the even FFT
        float t2re, t2im;
        cmul(t2re, t2im, t1re, t1im, tcos[i], tsin[i]);
        re(i) = t0re + t2re;
        im(i) = t2im - t0im;
        re(len2 - i) = t0re - t2re;
        im(len2 - i) = t2im + t0im;
    }

    fft(dst, src);
}

// ff_tx_dctIII
void FloatDct3::transform(float* dst, float* src) {
    const int len = m_len;
    const int len2 = len >> 1;
    const float* exp = m_dctExp.data();
    src[len] = 2 * src[len - 1];

    for (int i = len - 2; i >= 2; i -= 2) {
        const float val1 = src[i - 0];
        const float val2 = src[i - 1] - src[i + 1];
        cmul(src[i + 1], src[i], exp[len - i], exp[i], val1, val2);
    }

    rdftC2r(dst, src);

    for (int i = 0; i < len2; i++) {
        const float in1 = dst[i];
        const float in2 = dst[len - i - 1];
        const float c = exp[len + i];
        const float tmp1 = in1 + in2;
        float tmp2 = in1 - in2;
        tmp2 *= c;
        dst[i] = tmp1 + tmp2;
        dst[len - i - 1] = tmp1 - tmp2;
    }
}

} // namespace ma::video::detail
