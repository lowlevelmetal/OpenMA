// Bink 1 video decoder.
//
// C++ translation of FFmpeg n7.1's Bink video decoder (libavcodec/bink.c,
// binkdsp.c, binkdata.h, with the two trivial helpers it takes from
// hpeldsp.c (put_pixels8) and blockdsp.c (fill_block_tab); the 'b' revision
// is not needed), keeping its structure, its names (in comments) and its
// arithmetic, so the output is bit-identical. The bundle buffers and
// picture planes are addressed by offset and every read is bounded, where
// FFmpeg trusts its allocation sizes. n9.1 decodes the same (only error
// codes and a bit-count test written differently changed since).
//
// Original copyright notices:
//
//   Bink video decoder
//   Copyright (c) 2009 Konstantin Shishkov
//   Copyright (C) 2011 Peter Ross <pross@xvid.org>
//
//   Bink DSP routines
//   Copyright (c) 2009 Konstantin Shishkov
//
//   Half-pel DSP functions (hpeldsp.c)
//   Copyright (c) 2000, 2001 Fabrice Bellard
//   Copyright (c) 2002-2004 Michael Niedermayer <michaelni@gmx.at>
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

#include "video/BinkVideo.h"

#include "video/BitReader.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <format>
#include <utility>
#include <vector>

namespace ma::video {
namespace {

#include "video/BinkTables.inc"

using detail::BitReader;

constexpr std::uint32_t kFlagAlpha = 0x00100000; // BINK_FLAG_ALPHA

// Sources (enum Sources): the data types a plane's bitstream carries.
enum Source : int {
    kSrcBlockTypes = 0, // 8x8 block types
    kSrcSubBlockTypes,  // 16x16 block types (a subset of 8x8 block types)
    kSrcColors,         // pixel values used for different block types
    kSrcPattern,        // 8-bit values for 2-colour pattern fill
    kSrcXOff,           // X components of motion value
    kSrcYOff,           // Y components of motion value
    kSrcIntraDc,        // DC values for intrablocks with DCT
    kSrcInterDc,        // DC values for interblocks with DCT
    kSrcRun,            // run lengths for special fill block
    kNumSources
};
// FFmpeg sizes the bundle buffer for the 'b' revision's ten sources
// (BINKB_NB_SRC) and lays the bundles out one after the other in it; reads
// past a bundle's end land in the next one. Kept for identical results.
constexpr int kAllocatedSources = 10;

// enum BlockTypes
enum BlockType : int {
    kSkipBlock = 0, // skipped block
    kScaledBlock,   // block has size 16x16
    kMotionBlock,   // block is copied from previous frame with some offset
    kRunBlock,      // block is composed from runs of colours with custom scan order
    kResidueBlock,  // motion block with some difference added
    kIntraBlock,    // intra DCT block
    kFillBlock,     // block is filled with single colour
    kInterBlock,    // motion block with DCT applied to the difference
    kPatternBlock,  // block is filled with two colours following custom pattern
    kRawBlock,      // uncoded 8x8 block
};

constexpr std::uint8_t kRleLens[4] = {4, 8, 12, 32}; // bink_rlelens
constexpr int kDcStartBits = 11;                     // DC_START_BITS

// One of the 16 Huffman trees (bink_trees[], built by bink_init_vlcs with
// VLC_INIT_LE): codes are stored first bit lowest, so every index whose low
// `len` bits equal a code maps to its symbol.
struct VlcTable {
    int bits = 0;
    std::uint8_t sym[128]{};
    std::uint8_t len[128]{};
};

const std::array<VlcTable, 16>& binkTrees() {
    static const std::array<VlcTable, 16> trees = [] {
        std::array<VlcTable, 16> t{};
        for (int i = 0; i < 16; ++i) {
            VlcTable& v = t[static_cast<std::size_t>(i)];
            v.bits = kBinkTreeLens[i][15];
            const int size = 1 << v.bits;
            for (int s = 0; s < 16; ++s) {
                const int n = kBinkTreeLens[i][s];
                for (int idx = kBinkTreeBits[i][s]; idx < size; idx += 1 << n) {
                    v.sym[idx] = static_cast<std::uint8_t>(s);
                    v.len[idx] = static_cast<std::uint8_t>(n);
                }
            }
        }
        return t;
    }();
    return trees;
}

// Data needed to decode a 4-bit Huffman-coded value (struct Tree).
struct Tree {
    int vlcNum = 0;          // tree number (in bink_trees[])
    std::uint8_t syms[16]{}; // leaf value to symbol mapping
};

// Data for decoding one Bink data type (struct Bundle); offsets into the
// decoder's bundle buffer.
struct Bundle {
    int len = 0;                // length of number of entries to decode (in bits)
    Tree tree;                  // Huffman tree-related data
    std::ptrdiff_t data = 0;    // buffer for decoded symbols
    std::ptrdiff_t dataEnd = 0; // buffer end
    std::ptrdiff_t curDec = 0;  // the not yet decoded part of the buffer; -1 when done (NULL)
    std::ptrdiff_t curPtr = 0;  // the data that is not read from buffer yet
};

int log2Floor(unsigned v) {
    return std::bit_width(v) - 1; // av_log2 (v > 0)
}

int align(int v, int a) {
    return (v + a - 1) & ~(a - 1);
}

// MUL in binkdsp.c: the product wraps as unsigned, then shifts arithmetically.
int dspMul(int x, int y) {
    return static_cast<int>(static_cast<unsigned>(x) * static_cast<unsigned>(y)) >> 11;
}

constexpr int kA1 = 2896; // (1/sqrt(2))<<12
constexpr int kA2 = 2217;
constexpr int kA3 = 3784;
constexpr int kA4 = -5352;

// IDCT_TRANSFORM: one 8-point pass. `S` and `D` give the source and
// destination strides, `munge` the output rounding.
template <class Src, class Dst, class Munge>
void idctTransform(Dst* dest, int dStride, const Src* src, int sStride, Munge munge) {
    const auto s = [&](int i) { return static_cast<int>(src[i * sStride]); };
    const int a0 = s(0) + s(4);
    const int a1 = s(0) - s(4);
    const int a2 = s(2) + s(6);
    const int a3 = dspMul(kA1, s(2) - s(6));
    const int a4 = s(5) + s(3);
    const int a5 = s(5) - s(3);
    const int a6 = s(1) + s(7);
    const int a7 = s(1) - s(7);
    const int b0 = a4 + a6;
    const int b1 = dspMul(kA3, a5 + a7);
    const int b2 = dspMul(kA4, a5) - b0 + b1;
    const int b3 = dspMul(kA1, a6 - a4) - b2;
    const int b4 = dspMul(kA2, a7) + b3 - b1;
    dest[0 * dStride] = static_cast<Dst>(munge(a0 + a2 + b0));
    dest[1 * dStride] = static_cast<Dst>(munge(a1 + a3 - a2 + b2));
    dest[2 * dStride] = static_cast<Dst>(munge(a1 - a3 + a2 + b3));
    dest[3 * dStride] = static_cast<Dst>(munge(a0 - a2 - b4));
    dest[4 * dStride] = static_cast<Dst>(munge(a0 - a2 + b4));
    dest[5 * dStride] = static_cast<Dst>(munge(a1 - a3 + a2 - b3));
    dest[6 * dStride] = static_cast<Dst>(munge(a1 + a3 - a2 - b2));
    dest[7 * dStride] = static_cast<Dst>(munge(a0 + a2 - b0));
}

constexpr auto kMungeNone = [](int x) { return x; };
constexpr auto kMungeRow = [](int x) { return (x + 0x7F) >> 8; };

// bink_idct_col
void idctCol(int* dest, const std::int32_t* src) {
    if ((src[8] | src[16] | src[24] | src[32] | src[40] | src[48] | src[56]) == 0) {
        for (int i = 0; i < 8; ++i)
            dest[i * 8] = src[0];
    } else {
        idctTransform(dest, 8, src, 8, kMungeNone);
    }
}

// bink_idct_c
void idct(std::int32_t* block) {
    int temp[64];
    for (int i = 0; i < 8; ++i)
        idctCol(&temp[i], &block[i]);
    for (int i = 0; i < 8; ++i)
        idctTransform(&block[8 * i], 1, &temp[8 * i], 1, kMungeRow);
}

// bink_idct_add_c: the sums wrap to 8 bits, as in FFmpeg.
void idctAdd(std::uint8_t* dest, int linesize, std::int32_t* block) {
    idct(block);
    for (int i = 0; i < 8; ++i, dest += linesize, block += 8)
        for (int j = 0; j < 8; ++j)
            dest[j] = static_cast<std::uint8_t>(dest[j] + block[j]);
}

// bink_idct_put_c: the results are truncated to 8 bits, not clipped.
void idctPut(std::uint8_t* dest, int linesize, const std::int32_t* block) {
    int temp[64];
    for (int i = 0; i < 8; ++i)
        idctCol(&temp[i], &block[i]);
    for (int i = 0; i < 8; ++i)
        idctTransform(&dest[i * linesize], 1, &temp[8 * i], 1, kMungeRow);
}

// scale_block_c: every source pixel becomes a 2x2 square.
void scaleBlock(const std::uint8_t src[64], std::uint8_t* dst, int linesize) {
    for (int j = 0; j < 8; ++j) {
        std::uint8_t* d1 = dst + 2 * j * linesize;
        std::uint8_t* d2 = d1 + linesize;
        for (int i = 0; i < 8; ++i) {
            d1[2 * i] = d1[2 * i + 1] = src[i];
            d2[2 * i] = d2[2 * i + 1] = src[i];
        }
        src += 8;
    }
}

// add_pixels8_c: wraps to 8 bits.
void addPixels8(std::uint8_t* pixels, const std::int16_t* block, int lineSize) {
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < 8; ++j)
            pixels[j] = static_cast<std::uint8_t>(pixels[j] + block[j]);
        pixels += lineSize;
        block += 8;
    }
}

// put_pixels8 (hpeldsp): copies an 8x8 block row by row.
void putPixels8(std::uint8_t* dst, const std::uint8_t* src, int stride) {
    for (int i = 0; i < 8; ++i) {
        std::uint8_t row[8];
        std::memcpy(row, src + i * stride, 8);
        std::memcpy(dst + i * stride, row, 8);
    }
}

// fill_block_tab: a size x size square of one value.
void fillBlock(std::uint8_t* dst, std::uint8_t value, int stride, int size) {
    for (int i = 0; i < size; ++i)
        std::memset(dst + i * stride, value, static_cast<std::size_t>(size));
}

// merge: merges two consecutive lists of equal size by the bits read.
void merge(BitReader& gb, std::uint8_t* dst, const std::uint8_t* src, int size) {
    const std::uint8_t* src2 = src + size;
    int size2 = size;
    do {
        if (!gb.get1()) {
            *dst++ = *src++;
            size--;
        } else {
            *dst++ = *src2++;
            size2--;
        }
    } while (size && size2);
    while (size--)
        *dst++ = *src++;
    while (size2--)
        *dst++ = *src2++;
}

// read_tree: the Huffman tree a bundle uses.
bool readTree(BitReader& gb, Tree& tree) {
    std::uint8_t tmp1[16] = {}, tmp2[16] = {};
    std::uint8_t* in = tmp1;
    std::uint8_t* out = tmp2;
    if (gb.left() < 4)
        return false;
    tree.vlcNum = static_cast<int>(gb.get(4));
    if (!tree.vlcNum) {
        for (int i = 0; i < 16; ++i)
            tree.syms[i] = static_cast<std::uint8_t>(i);
        return true;
    }
    if (gb.get1()) {
        int len = static_cast<int>(gb.get(3));
        for (int i = 0; i <= len; ++i) {
            tree.syms[i] = static_cast<std::uint8_t>(gb.get(4));
            tmp1[tree.syms[i]] = 1;
        }
        for (int i = 0; i < 16 && len < 16 - 1; ++i)
            if (!tmp1[i])
                tree.syms[++len] = static_cast<std::uint8_t>(i);
    } else {
        const int len = static_cast<int>(gb.get(2));
        for (int i = 0; i < 16; ++i)
            in[i] = static_cast<std::uint8_t>(i);
        for (int i = 0; i <= len; ++i) {
            const int size = 1 << i;
            for (int t = 0; t < 16; t += size << 1)
                merge(gb, out + t, in + t, size);
            std::swap(in, out);
        }
        std::memcpy(tree.syms, in, 16);
    }
    return true;
}

} // namespace

struct BinkVideoDecoder::Impl {
    int width = 0, height = 0;
    char version = 0; // internal Bink file version
    bool hasAlpha = false;
    bool swapPlanes = false;
    unsigned frameNum = 0;
    const std::array<VlcTable, 16>* trees = nullptr;

    std::vector<std::uint8_t> bundleBuf;
    Bundle bundle[kNumSources];
    Tree colHigh[16];   // trees for decoding high nibble in "colours" data type
    int colLastval = 0; // value of last decoded high nibble in "colours" data type

    // Two pictures in FFmpeg's buffer layout: `cur` is written by the next
    // decode, the other one is the reference once `hasLast` is set.
    int stride[4] = {}, rows[4] = {};
    std::vector<std::uint8_t> planes[2][4];
    int cur = 0;
    bool hasLast = false;

    // --- bundle access ---
    std::uint8_t byteAt(std::ptrdiff_t off) const {
        return (off >= 0 && off < static_cast<std::ptrdiff_t>(bundleBuf.size()))
                   ? bundleBuf[static_cast<std::size_t>(off)]
                   : 0;
    }
    std::int16_t int16At(std::ptrdiff_t off) const {
        if (off < 0 || off + 2 > static_cast<std::ptrdiff_t>(bundleBuf.size()))
            return 0;
        std::int16_t v;
        std::memcpy(&v, bundleBuf.data() + off, 2);
        return v;
    }
    void putInt16(std::ptrdiff_t off, int v) {
        const auto s = static_cast<std::int16_t>(v);
        std::memcpy(bundleBuf.data() + off, &s, 2);
    }

    int getHuff(BitReader& gb, const Tree& tree) const {
        const VlcTable& t = (*trees)[static_cast<std::size_t>(tree.vlcNum)];
        const std::uint32_t idx = gb.peek(t.bits);
        gb.skip(t.len[idx]);
        return tree.syms[t.sym[idx]];
    }

    // get_value: the next value of a bundle.
    int getValue(int b) {
        Bundle& bd = bundle[b];
        if (b < kSrcXOff || b == kSrcRun)
            return byteAt(bd.curPtr++);
        if (b == kSrcXOff || b == kSrcYOff)
            return static_cast<std::int8_t>(byteAt(bd.curPtr++));
        const int ret = int16At(bd.curPtr);
        bd.curPtr += 2;
        return ret;
    }

    void initLengths(int w, int bw);
    bool readBundle(BitReader& gb, int bundleNum);
    // The read_* functions return false on corrupt data. CHECK_READ_VAL
    // returns early (successfully) when the bundle needs no data now.
    bool checkReadVal(BitReader& gb, Bundle& b, int& t);
    bool readRuns(BitReader& gb, Bundle& b);
    bool readMotionValues(BitReader& gb, Bundle& b);
    bool readBlockTypes(BitReader& gb, Bundle& b);
    bool readPatterns(BitReader& gb, Bundle& b);
    bool readColors(BitReader& gb, Bundle& b);
    bool readDcs(BitReader& gb, Bundle& b, int startBits, bool hasSign);
    int readDctCoeffs(BitReader& gb, std::int32_t block[64], const std::uint8_t* scan, int& coefCountOut,
                      int coefIdx[64], int q);
    void readResidue(BitReader& gb, std::int16_t block[64], int masksCount);
    bool putPixels(std::uint8_t* dst, const std::uint8_t* prev, int stride, const std::uint8_t* refStart,
                   const std::uint8_t* refEnd);
    bool decodePlane(BitReader& gb, int planeIdx, bool isChroma, std::string* error);
};

// init_lengths: the bit widths of each bundle's entry count.
void BinkVideoDecoder::Impl::initLengths(int w, int bw) {
    w = align(w, 8);
    bundle[kSrcBlockTypes].len = log2Floor(static_cast<unsigned>((w >> 3) + 511)) + 1;
    bundle[kSrcSubBlockTypes].len = log2Floor(static_cast<unsigned>((w >> 4) + 511)) + 1;
    bundle[kSrcColors].len = log2Floor(static_cast<unsigned>(bw * 64 + 511)) + 1;
    bundle[kSrcIntraDc].len = bundle[kSrcInterDc].len = bundle[kSrcXOff].len = bundle[kSrcYOff].len =
        log2Floor(static_cast<unsigned>((w >> 3) + 511)) + 1;
    bundle[kSrcPattern].len = log2Floor(static_cast<unsigned>((bw << 3) + 511)) + 1;
    bundle[kSrcRun].len = log2Floor(static_cast<unsigned>(bw * 48 + 511)) + 1;
}

// read_bundle: prepares a bundle for a plane.
bool BinkVideoDecoder::Impl::readBundle(BitReader& gb, int bundleNum) {
    if (bundleNum == kSrcColors) {
        for (auto& t : colHigh)
            if (!readTree(gb, t))
                return false;
        colLastval = 0;
    }
    if (bundleNum != kSrcIntraDc && bundleNum != kSrcInterDc)
        if (!readTree(gb, bundle[bundleNum].tree))
            return false;
    bundle[bundleNum].curDec = bundle[bundleNum].curPtr = bundle[bundleNum].data;
    return true;
}

// CHECK_READ_VAL: true with `t` set when entries follow; true with t = 0
// when nothing is to be read now.
bool BinkVideoDecoder::Impl::checkReadVal(BitReader& gb, Bundle& b, int& t) {
    t = 0;
    if (b.curDec < 0 || b.curDec > b.curPtr)
        return true;
    t = static_cast<int>(gb.get(b.len));
    if (!t)
        b.curDec = -1;
    return true;
}

// read_runs
bool BinkVideoDecoder::Impl::readRuns(BitReader& gb, Bundle& b) {
    int t;
    checkReadVal(gb, b, t);
    if (!t)
        return true;
    const std::ptrdiff_t decEnd = b.curDec + t;
    if (decEnd > b.dataEnd)
        return false; // "Run value went out of bounds"
    if (gb.left() < 1)
        return false;
    if (gb.get1()) {
        const int v = static_cast<int>(gb.get(4));
        std::memset(bundleBuf.data() + b.curDec, v, static_cast<std::size_t>(t));
        b.curDec += t;
    } else {
        while (b.curDec < decEnd)
            bundleBuf[static_cast<std::size_t>(b.curDec++)] = static_cast<std::uint8_t>(getHuff(gb, b.tree));
    }
    return true;
}

// read_motion_values
bool BinkVideoDecoder::Impl::readMotionValues(BitReader& gb, Bundle& b) {
    int t;
    checkReadVal(gb, b, t);
    if (!t)
        return true;
    const std::ptrdiff_t decEnd = b.curDec + t;
    if (decEnd > b.dataEnd)
        return false; // "Too many motion values"
    if (gb.left() < 1)
        return false;
    if (gb.get1()) {
        int v = static_cast<int>(gb.get(4));
        if (v) {
            const int sign = -static_cast<int>(gb.get1());
            v = (v ^ sign) - sign;
        }
        std::memset(bundleBuf.data() + b.curDec, v & 0xFF, static_cast<std::size_t>(t));
        b.curDec += t;
    } else {
        while (b.curDec < decEnd) {
            int v = getHuff(gb, b.tree);
            if (v) {
                const int sign = -static_cast<int>(gb.get1());
                v = (v ^ sign) - sign;
            }
            bundleBuf[static_cast<std::size_t>(b.curDec++)] = static_cast<std::uint8_t>(v);
        }
    }
    return true;
}

// read_block_types
bool BinkVideoDecoder::Impl::readBlockTypes(BitReader& gb, Bundle& b) {
    int t;
    int last = 0;
    checkReadVal(gb, b, t);
    if (!t)
        return true;
    if (version == 'k') {
        t ^= 0xBB;
        if (t == 0) {
            b.curDec = -1;
            return true;
        }
    }
    const std::ptrdiff_t decEnd = b.curDec + t;
    if (decEnd > b.dataEnd)
        return false; // "Too many block type values"
    if (gb.left() < 1)
        return false;
    if (gb.get1()) {
        const int v = static_cast<int>(gb.get(4));
        std::memset(bundleBuf.data() + b.curDec, v, static_cast<std::size_t>(t));
        b.curDec += t;
    } else {
        while (b.curDec < decEnd) {
            const int v = getHuff(gb, b.tree);
            if (v < 12) {
                last = v;
                bundleBuf[static_cast<std::size_t>(b.curDec++)] = static_cast<std::uint8_t>(v);
            } else {
                const int run = kRleLens[v - 12];
                if (decEnd - b.curDec < run)
                    return false;
                std::memset(bundleBuf.data() + b.curDec, last, static_cast<std::size_t>(run));
                b.curDec += run;
            }
        }
    }
    return true;
}

// read_patterns
bool BinkVideoDecoder::Impl::readPatterns(BitReader& gb, Bundle& b) {
    int t;
    checkReadVal(gb, b, t);
    if (!t)
        return true;
    const std::ptrdiff_t decEnd = b.curDec + t;
    if (decEnd > b.dataEnd)
        return false; // "Too many pattern values"
    while (b.curDec < decEnd) {
        if (gb.left() < 2)
            return false;
        int v = getHuff(gb, b.tree);
        v |= getHuff(gb, b.tree) << 4;
        bundleBuf[static_cast<std::size_t>(b.curDec++)] = static_cast<std::uint8_t>(v);
    }
    return true;
}

// read_colors
bool BinkVideoDecoder::Impl::readColors(BitReader& gb, Bundle& b) {
    int t;
    checkReadVal(gb, b, t);
    if (!t)
        return true;
    const std::ptrdiff_t decEnd = b.curDec + t;
    if (decEnd > b.dataEnd)
        return false; // "Too many color values"
    if (gb.left() < 1)
        return false;
    // Revisions before 'i' store colours as sign and magnitude around 0x80.
    const auto oldColor = [this](int v) {
        if (version < 'i') {
            const int sign = static_cast<std::int8_t>(v) >> 7;
            v = ((v & 0x7F) ^ sign) - sign;
            v += 0x80;
        }
        return v;
    };
    if (gb.get1()) {
        colLastval = getHuff(gb, colHigh[colLastval]);
        int v = getHuff(gb, b.tree);
        v = oldColor((colLastval << 4) | v);
        std::memset(bundleBuf.data() + b.curDec, v & 0xFF, static_cast<std::size_t>(t));
        b.curDec += t;
    } else {
        while (b.curDec < decEnd) {
            if (gb.left() < 2)
                return false;
            colLastval = getHuff(gb, colHigh[colLastval]);
            int v = getHuff(gb, b.tree);
            v = oldColor((colLastval << 4) | v);
            bundleBuf[static_cast<std::size_t>(b.curDec++)] = static_cast<std::uint8_t>(v);
        }
    }
    return true;
}

// read_dcs: DC values as 16-bit numbers in the byte buffer.
bool BinkVideoDecoder::Impl::readDcs(BitReader& gb, Bundle& b, int startBits, bool hasSign) {
    int len;
    checkReadVal(gb, b, len);
    if (!len)
        return true;
    std::ptrdiff_t dst = b.curDec;
    const std::ptrdiff_t dstEnd = b.dataEnd;
    const int firstBits = startBits - (hasSign ? 1 : 0);
    if (gb.left() < firstBits)
        return false;
    int v = static_cast<int>(gb.get(firstBits));
    if (v && hasSign) {
        const int sign = -static_cast<int>(gb.get1());
        v = (v ^ sign) - sign;
    }
    if ((dstEnd - dst) / 2 < 1)
        return false;
    putInt16(dst, v);
    dst += 2;
    len--;
    for (int i = 0; i < len; i += 8) {
        const int len2 = std::min(len - i, 8);
        if ((dstEnd - dst) / 2 < len2)
            return false;
        const int bsize = static_cast<int>(gb.get(4));
        if (bsize) {
            for (int j = 0; j < len2; ++j) {
                int v2 = static_cast<int>(gb.get(bsize));
                if (v2) {
                    const int sign = -static_cast<int>(gb.get1());
                    v2 = (v2 ^ sign) - sign;
                }
                v += v2;
                putInt16(dst, v);
                dst += 2;
                if (v < -32768 || v > 32767)
                    return false; // "DC value went out of bounds"
            }
        } else {
            for (int j = 0; j < len2; ++j) {
                putInt16(dst, v);
                dst += 2;
            }
        }
    }
    b.curDec = dst;
    return true;
}

// read_dct_coeffs: an 8x8 block of DCT coefficients. Returns the quantiser
// index, or -1 on corrupt data.
int BinkVideoDecoder::Impl::readDctCoeffs(BitReader& gb, std::int32_t block[64], const std::uint8_t* scan,
                                          int& coefCountOut, int coefIdx[64], int q) {
    int coefList[128];
    int modeList[128];
    int listStart = 64, listEnd = 64;
    int coefCount = 0;

    if (gb.left() < 4)
        return -1;

    coefList[listEnd] = 4;
    modeList[listEnd++] = 0;
    coefList[listEnd] = 24;
    modeList[listEnd++] = 0;
    coefList[listEnd] = 44;
    modeList[listEnd++] = 0;
    coefList[listEnd] = 1;
    modeList[listEnd++] = 3;
    coefList[listEnd] = 2;
    modeList[listEnd++] = 3;
    coefList[listEnd] = 3;
    modeList[listEnd++] = 3;

    // A coefficient of `bits` magnitude bits and a sign.
    const auto readCoef = [&gb](int bits) {
        if (!bits)
            return 1 - (static_cast<int>(gb.get1()) << 1);
        int t = static_cast<int>(gb.get(bits)) | 1 << bits;
        const int sign = -static_cast<int>(gb.get1());
        return (t ^ sign) - sign;
    };

    for (int bits = static_cast<int>(gb.get(4)) - 1; bits >= 0; bits--) {
        int listPos = listStart;
        while (listPos < listEnd) {
            if (!(modeList[listPos] | coefList[listPos]) || !gb.get1()) {
                listPos++;
                continue;
            }
            int ccoef = coefList[listPos];
            const int mode = modeList[listPos];
            switch (mode) {
            case 0:
            case 2:
                if (mode == 0) {
                    coefList[listPos] = ccoef + 4;
                    modeList[listPos] = 1;
                } else {
                    coefList[listPos] = 0;
                    modeList[listPos++] = 0;
                }
                for (int i = 0; i < 4; i++, ccoef++) {
                    if (gb.get1()) {
                        coefList[--listStart] = ccoef;
                        modeList[listStart] = 3;
                    } else {
                        block[scan[ccoef]] = readCoef(bits);
                        coefIdx[coefCount++] = ccoef;
                    }
                }
                break;
            case 1:
                modeList[listPos] = 2;
                for (int i = 0; i < 3; i++) {
                    ccoef += 4;
                    coefList[listEnd] = ccoef;
                    modeList[listEnd++] = 2;
                }
                break;
            case 3:
                block[scan[ccoef]] = readCoef(bits);
                coefIdx[coefCount++] = ccoef;
                coefList[listPos] = 0;
                modeList[listPos++] = 0;
                break;
            default:
                break;
            }
        }
    }

    int quantIdx;
    if (q == -1) {
        quantIdx = static_cast<int>(gb.get(4));
    } else {
        quantIdx = q;
        if (static_cast<unsigned>(quantIdx) > 15u)
            return -1; // "quant_index out of range"
    }
    coefCountOut = coefCount;
    return quantIdx;
}

namespace {

// unquantize_dct_coeffs: the products wrap as unsigned.
void unquantizeDctCoeffs(std::int32_t block[64], const std::int32_t quant[64], int coefCount,
                         const int coefIdx[64], const std::uint8_t* scan) {
    const auto mul = [](std::int32_t v, std::int32_t qv) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(v) * static_cast<std::uint32_t>(qv)) >>
               11;
    };
    block[0] = mul(block[0], quant[0]);
    for (int i = 0; i < coefCount; i++) {
        const int idx = coefIdx[i];
        block[scan[idx]] = mul(block[scan[idx]], quant[idx]);
    }
}

} // namespace

// read_residue: an 8x8 block of differences after motion compensation.
void BinkVideoDecoder::Impl::readResidue(BitReader& gb, std::int16_t block[64], int masksCount) {
    int coefList[128];
    int modeList[128];
    int listStart = 64, listEnd = 64;
    int nzCoeff[64];
    int nzCoeffCount = 0;

    coefList[listEnd] = 4;
    modeList[listEnd++] = 0;
    coefList[listEnd] = 24;
    modeList[listEnd++] = 0;
    coefList[listEnd] = 44;
    modeList[listEnd++] = 0;
    coefList[listEnd] = 0;
    modeList[listEnd++] = 2;

    for (int mask = 1 << gb.get(3); mask; mask >>= 1) {
        for (int i = 0; i < nzCoeffCount; i++) {
            if (!gb.get1())
                continue;
            if (block[nzCoeff[i]] < 0)
                block[nzCoeff[i]] = static_cast<std::int16_t>(block[nzCoeff[i]] - mask);
            else
                block[nzCoeff[i]] = static_cast<std::int16_t>(block[nzCoeff[i]] + mask);
            masksCount--;
            if (masksCount < 0)
                return;
        }
        int listPos = listStart;
        while (listPos < listEnd) {
            if (!(coefList[listPos] | modeList[listPos]) || !gb.get1()) {
                listPos++;
                continue;
            }
            int ccoef = coefList[listPos];
            const int mode = modeList[listPos];
            switch (mode) {
            case 0:
            case 2:
                if (mode == 0) {
                    coefList[listPos] = ccoef + 4;
                    modeList[listPos] = 1;
                } else {
                    coefList[listPos] = 0;
                    modeList[listPos++] = 0;
                }
                for (int i = 0; i < 4; i++, ccoef++) {
                    if (gb.get1()) {
                        coefList[--listStart] = ccoef;
                        modeList[listStart] = 3;
                    } else {
                        nzCoeff[nzCoeffCount++] = kBinkScan[ccoef];
                        const int sign = -static_cast<int>(gb.get1());
                        block[kBinkScan[ccoef]] = static_cast<std::int16_t>((mask ^ sign) - sign);
                        masksCount--;
                        if (masksCount < 0)
                            return;
                    }
                }
                break;
            case 1:
                modeList[listPos] = 2;
                for (int i = 0; i < 3; i++) {
                    ccoef += 4;
                    coefList[listEnd] = ccoef;
                    modeList[listEnd++] = 2;
                }
                break;
            case 3: {
                nzCoeff[nzCoeffCount++] = kBinkScan[ccoef];
                const int sign = -static_cast<int>(gb.get1());
                block[kBinkScan[ccoef]] = static_cast<std::int16_t>((mask ^ sign) - sign);
                coefList[listPos] = 0;
                modeList[listPos++] = 0;
                masksCount--;
                if (masksCount < 0)
                    return;
                break;
            }
            default:
                break;
            }
        }
    }
}

// bink_put_pixels: a motion-compensated copy from the previous picture.
bool BinkVideoDecoder::Impl::putPixels(std::uint8_t* dst, const std::uint8_t* prev, int lineStride,
                                       const std::uint8_t* refStart, const std::uint8_t* refEnd) {
    const int xoff = getValue(kSrcXOff);
    const int yoff = getValue(kSrcYOff);
    // Compared as offsets from the reference plane (FFmpeg compares pointers).
    const std::ptrdiff_t ref = (prev - refStart) + xoff + static_cast<std::ptrdiff_t>(yoff) * lineStride;
    if (ref < 0 || ref > refEnd - refStart)
        return false; // "Copy out of bounds"
    putPixels8(dst, refStart + ref, lineStride);
    return true;
}

// bink_decode_plane
bool BinkVideoDecoder::Impl::decodePlane(BitReader& gb, int planeIdx, bool isChroma, std::string* error) {
    const auto fail = [&](const char* what) {
        if (error)
            *error = std::format("plane {}: {}", planeIdx, what);
        return false;
    };
    std::uint8_t* frame = planes[cur][planeIdx].data();
    const std::uint8_t* last = hasLast ? planes[cur ^ 1][planeIdx].data() : nullptr;
    const int lineStride = stride[planeIdx];
    // c->last->linesize is 0 until a picture has been decoded, which limits
    // the first picture's motion to its top block row.
    const int lastStride = hasLast ? lineStride : 0;
    const int bw = isChroma ? (width + 15) >> 4 : (width + 7) >> 3;
    const int bh = isChroma ? (height + 15) >> 4 : (height + 7) >> 3;
    const int planeWidth = width >> (isChroma ? 1 : 0);
    const int planeHeight = height >> (isChroma ? 1 : 0);

    alignas(32) std::int16_t block[64];
    alignas(16) std::uint8_t ublock[64];
    alignas(16) std::int32_t dctblock[64];
    int coordmap[64];
    int coefCount = 0, coefIdx[64];

    if (version == 'k' && gb.get1()) {
        const int fill = static_cast<int>(gb.get(8));
        for (int i = 0; i < planeHeight; i++)
            std::memset(frame + i * lineStride, fill, static_cast<std::size_t>(planeWidth));
    } else {
        initLengths(std::max(planeWidth, 8), bw);
        for (int i = 0; i < kNumSources; i++)
            if (!readBundle(gb, i))
                return fail("truncated bundle header");

        const std::uint8_t* refStart = last ? last : frame;
        const std::uint8_t* refEnd =
            refStart + static_cast<std::ptrdiff_t>(bw - 1 + lastStride * (bh - 1)) * 8;

        for (int i = 0; i < 64; i++)
            coordmap[i] = (i & 7) + (i >> 3) * lineStride;

        for (int by = 0; by < bh; by++) {
            if (!readBlockTypes(gb, bundle[kSrcBlockTypes]) ||
                !readBlockTypes(gb, bundle[kSrcSubBlockTypes]) || !readColors(gb, bundle[kSrcColors]) ||
                !readPatterns(gb, bundle[kSrcPattern]) || !readMotionValues(gb, bundle[kSrcXOff]) ||
                !readMotionValues(gb, bundle[kSrcYOff]) ||
                !readDcs(gb, bundle[kSrcIntraDc], kDcStartBits, false) ||
                !readDcs(gb, bundle[kSrcInterDc], kDcStartBits, true) || !readRuns(gb, bundle[kSrcRun]))
                return fail("corrupt bundle data");

            std::uint8_t* dst = frame + 8 * by * lineStride;
            const std::uint8_t* prev = (last ? last : frame) + 8 * by * lineStride;
            for (int bx = 0; bx < bw; bx++, dst += 8, prev += 8) {
                int blk = getValue(kSrcBlockTypes);
                // 16x16 block type on odd line means part of the already decoded block, so skip it
                if (((by & 1) || (bx & 1)) && blk == kScaledBlock) {
                    bx++;
                    dst += 8;
                    prev += 8;
                    continue;
                }
                switch (blk) {
                case kSkipBlock:
                    putPixels8(dst, prev, lineStride);
                    break;
                case kScaledBlock:
                    blk = getValue(kSrcSubBlockTypes);
                    switch (blk) {
                    case kRunBlock: {
                        if (gb.left() < 4)
                            return fail("truncated run block");
                        const std::uint8_t* scan = kBinkPatterns[gb.get(4)];
                        int i = 0;
                        do {
                            const int run = getValue(kSrcRun) + 1;
                            i += run;
                            if (i > 64)
                                return fail("run went out of bounds");
                            if (gb.get1()) {
                                const int v = getValue(kSrcColors);
                                for (int j = 0; j < run; j++)
                                    ublock[*scan++] = static_cast<std::uint8_t>(v);
                            } else {
                                for (int j = 0; j < run; j++)
                                    ublock[*scan++] = static_cast<std::uint8_t>(getValue(kSrcColors));
                            }
                        } while (i < 63);
                        if (i == 63)
                            ublock[*scan++] = static_cast<std::uint8_t>(getValue(kSrcColors));
                        break;
                    }
                    case kIntraBlock: {
                        std::memset(dctblock, 0, sizeof(dctblock));
                        dctblock[0] = getValue(kSrcIntraDc);
                        const int quantIdx = readDctCoeffs(gb, dctblock, kBinkScan, coefCount, coefIdx, -1);
                        if (quantIdx < 0)
                            return fail("corrupt DCT block");
                        unquantizeDctCoeffs(dctblock, kBinkIntraQuant[quantIdx], coefCount, coefIdx,
                                            kBinkScan);
                        idctPut(ublock, 8, dctblock);
                        break;
                    }
                    case kFillBlock: {
                        const int v = getValue(kSrcColors);
                        fillBlock(dst, static_cast<std::uint8_t>(v), lineStride, 16);
                        break;
                    }
                    case kPatternBlock: {
                        int col[2];
                        for (int i = 0; i < 2; i++)
                            col[i] = getValue(kSrcColors);
                        for (int j = 0; j < 8; j++) {
                            int v = getValue(kSrcPattern);
                            for (int i = 0; i < 8; i++, v >>= 1)
                                ublock[i + j * 8] = static_cast<std::uint8_t>(col[v & 1]);
                        }
                        break;
                    }
                    case kRawBlock:
                        for (int j = 0; j < 8; j++)
                            for (int i = 0; i < 8; i++)
                                ublock[i + j * 8] = static_cast<std::uint8_t>(getValue(kSrcColors));
                        break;
                    default:
                        return fail("incorrect 16x16 block type");
                    }
                    if (blk != kFillBlock)
                        scaleBlock(ublock, dst, lineStride);
                    bx++;
                    dst += 8;
                    prev += 8;
                    break;
                case kMotionBlock:
                    if (!putPixels(dst, prev, lineStride, refStart, refEnd))
                        return fail("copy out of bounds");
                    break;
                case kRunBlock: {
                    const std::uint8_t* scan = kBinkPatterns[gb.get(4)];
                    int i = 0;
                    do {
                        const int run = getValue(kSrcRun) + 1;
                        i += run;
                        if (i > 64)
                            return fail("run went out of bounds");
                        if (gb.get1()) {
                            const int v = getValue(kSrcColors);
                            for (int j = 0; j < run; j++)
                                dst[coordmap[*scan++]] = static_cast<std::uint8_t>(v);
                        } else {
                            for (int j = 0; j < run; j++)
                                dst[coordmap[*scan++]] = static_cast<std::uint8_t>(getValue(kSrcColors));
                        }
                    } while (i < 63);
                    if (i == 63)
                        dst[coordmap[*scan++]] = static_cast<std::uint8_t>(getValue(kSrcColors));
                    break;
                }
                case kResidueBlock: {
                    if (!putPixels(dst, prev, lineStride, refStart, refEnd))
                        return fail("copy out of bounds");
                    std::memset(block, 0, sizeof(block));
                    const int v = static_cast<int>(gb.get(7));
                    readResidue(gb, block, v);
                    addPixels8(dst, block, lineStride);
                    break;
                }
                case kIntraBlock: {
                    std::memset(dctblock, 0, sizeof(dctblock));
                    dctblock[0] = getValue(kSrcIntraDc);
                    const int quantIdx = readDctCoeffs(gb, dctblock, kBinkScan, coefCount, coefIdx, -1);
                    if (quantIdx < 0)
                        return fail("corrupt DCT block");
                    unquantizeDctCoeffs(dctblock, kBinkIntraQuant[quantIdx], coefCount, coefIdx, kBinkScan);
                    idctPut(dst, lineStride, dctblock);
                    break;
                }
                case kFillBlock: {
                    const int v = getValue(kSrcColors);
                    fillBlock(dst, static_cast<std::uint8_t>(v), lineStride, 8);
                    break;
                }
                case kInterBlock: {
                    if (!putPixels(dst, prev, lineStride, refStart, refEnd))
                        return fail("copy out of bounds");
                    std::memset(dctblock, 0, sizeof(dctblock));
                    dctblock[0] = getValue(kSrcInterDc);
                    const int quantIdx = readDctCoeffs(gb, dctblock, kBinkScan, coefCount, coefIdx, -1);
                    if (quantIdx < 0)
                        return fail("corrupt DCT block");
                    unquantizeDctCoeffs(dctblock, kBinkInterQuant[quantIdx], coefCount, coefIdx, kBinkScan);
                    idctAdd(dst, lineStride, dctblock);
                    break;
                }
                case kPatternBlock: {
                    int col[2];
                    for (int i = 0; i < 2; i++)
                        col[i] = getValue(kSrcColors);
                    for (int i = 0; i < 8; i++) {
                        int v = getValue(kSrcPattern);
                        for (int j = 0; j < 8; j++, v >>= 1)
                            dst[i * lineStride + j] = static_cast<std::uint8_t>(col[v & 1]);
                    }
                    break;
                }
                case kRawBlock: {
                    Bundle& colors = bundle[kSrcColors];
                    for (int i = 0; i < 8; i++)
                        for (int j = 0; j < 8; j++)
                            dst[i * lineStride + j] = byteAt(colors.curPtr + i * 8 + j);
                    colors.curPtr += 64;
                    break;
                }
                default:
                    return fail("unknown block type");
                }
            }
        }
    }

    // The next plane's data starts at a 32-bit boundary.
    if (gb.count() & 0x1F)
        gb.skip(32 - static_cast<int>(gb.count() & 0x1F));
    return true;
}

BinkVideoDecoder::BinkVideoDecoder() : m(std::make_unique<Impl>()) {}
BinkVideoDecoder::~BinkVideoDecoder() = default;

bool BinkVideoDecoder::init(std::uint32_t fourcc, std::uint32_t videoFlags, int width, int height,
                            std::string* error) {
    const char version = static_cast<char>(fourcc >> 24);
    if ((fourcc & 0xFFFFFF) != 0x4B4942 || version < 'c' || version > 'k') {
        if (error)
            *error = version == 'b' ? "Bink revision 'b' is not supported" : "not Bink 1 video";
        return false;
    }
    if (width <= 0 || height <= 0 || width > 7680 || height > 4800) {
        if (error)
            *error = std::format("invalid picture size {}x{}", width, height);
        return false;
    }
    auto impl = std::make_unique<Impl>();
    Impl& c = *impl;
    c.width = width;
    c.height = height;
    c.version = version;
    c.hasAlpha = (videoFlags & kFlagAlpha) != 0;
    c.swapPlanes = version >= 'h';
    c.trees = &binkTrees();

    // init_bundles: one buffer, the bundles back to back.
    const int bw = (width + 7) >> 3;
    const int bh = (height + 7) >> 3;
    const std::ptrdiff_t blocks = static_cast<std::ptrdiff_t>(bw) * bh;
    c.bundleBuf.assign(static_cast<std::size_t>(blocks * 64 * kAllocatedSources), 0);
    for (int i = 0; i < kNumSources; i++) {
        c.bundle[i].data = blocks * 64 * i;
        c.bundle[i].dataEnd = blocks * 64 * (i + 1);
    }

    // FFmpeg's picture buffers (avcodec_default_get_buffer2 for Bink on an
    // x86-64 build, STRIDE_ALIGN 64): the size rounded up to 32 pixels, the
    // line size grown until every plane's is a multiple of 64 bytes, zeroed
    // padding. The padding is only ever read by motion vectors that reach
    // outside the picture.
    int w = align(width, 32);
    const int h = align(height, 32);
    for (;;) {
        const int chroma = (w + 1) >> 1;
        if (w % 64 == 0 && chroma % 64 == 0)
            break;
        w += w & ~(w - 1);
    }
    c.stride[0] = c.stride[3] = w;
    c.stride[1] = c.stride[2] = (w + 1) >> 1;
    c.rows[0] = c.rows[3] = h;
    c.rows[1] = c.rows[2] = (h + 1) >> 1;
    for (auto& picture : c.planes)
        for (int p = 0; p < 4; ++p)
            if (p < 3 || c.hasAlpha)
                picture[p].assign(
                    static_cast<std::size_t>(c.stride[p]) * static_cast<std::size_t>(c.rows[p]) + 80, 0);
    m = std::move(impl);
    return true;
}

bool BinkVideoDecoder::decode(std::span<const std::byte> packet, std::string* error) {
    Impl& c = *m;
    if (c.width == 0) {
        if (error)
            *error = "decoder not initialised";
        return false;
    }
    BitReader gb(std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
    const std::int64_t bitsCount = static_cast<std::int64_t>(packet.size()) * 8;

    if (c.hasAlpha) {
        if (c.version >= 'i')
            gb.skip(32);
        if (!c.decodePlane(gb, 3, false, error))
            return false;
    }
    if (c.version >= 'i')
        gb.skip(32);

    c.frameNum++;

    for (int plane = 0; plane < 3; plane++) {
        const int planeIdx = (!plane || !c.swapPlanes) ? plane : (plane ^ 3);
        if (!c.decodePlane(gb, planeIdx, plane != 0, error))
            return false;
        if (gb.count() >= bitsCount)
            break;
    }

    // The new picture becomes the reference (av_frame_replace(c->last, frame)).
    c.cur ^= 1;
    c.hasLast = true;
    return true;
}

void BinkVideoDecoder::flush() {
    m->frameNum = 0;
}

bool BinkVideoDecoder::hasPicture() const {
    return m->hasLast;
}

int BinkVideoDecoder::width() const {
    return m->width;
}
int BinkVideoDecoder::height() const {
    return m->height;
}
bool BinkVideoDecoder::hasAlpha() const {
    return m->hasAlpha;
}
ColorRange BinkVideoDecoder::range() const {
    return m->version == 'k' ? ColorRange::Full : ColorRange::Limited;
}

BinkVideoDecoder::PlaneView BinkVideoDecoder::plane(int index) const {
    const Impl& c = *m;
    PlaneView v;
    if (index < 0 || index > 3 || !c.hasLast || (index == 3 && !c.hasAlpha))
        return v;
    const bool chroma = index == 1 || index == 2;
    v.data = c.planes[c.cur ^ 1][index].data();
    v.stride = c.stride[index];
    v.width = chroma ? (c.width + 1) >> 1 : c.width;
    v.height = chroma ? (c.height + 1) >> 1 : c.height;
    return v;
}

void BinkVideoDecoder::picture(YuvFrame& out) const {
    const Impl& c = *m;
    if (!c.hasLast) {
        out.setBlack(c.width, c.height, range(), c.hasAlpha);
        return;
    }
    out.width = c.width;
    out.height = c.height;
    out.chromaWidth = (c.width + 1) >> 1;
    out.chromaHeight = (c.height + 1) >> 1;
    out.range = range();
    std::vector<std::uint8_t>* dst[4] = {&out.y, &out.u, &out.v, &out.a};
    for (int p = 0; p < 4; ++p) {
        const PlaneView v = plane(p);
        if (!v.data) {
            dst[p]->clear();
            continue;
        }
        dst[p]->resize(static_cast<std::size_t>(v.width) * static_cast<std::size_t>(v.height));
        for (int y = 0; y < v.height; ++y)
            std::memcpy(dst[p]->data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(v.width),
                        v.data + static_cast<std::size_t>(y) * static_cast<std::size_t>(v.stride),
                        static_cast<std::size_t>(v.width));
    }
}

} // namespace ma::video
