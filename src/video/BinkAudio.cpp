// Bink audio decoder (DCT codec).
//
// C++ translation of FFmpeg n7.1's Bink audio decoder (libavcodec/binkaudio.c,
// the DCT variant; the band edges are ff_wma_critical_freqs from
// libavcodec/wma_freqs.c), keeping the order of every float operation, so
// the output is bit-identical to FFmpeg's (with its C transforms). The RDFT
// variant (tracks without the DCT flag) is not needed by MechAssault and is
// left out.
//
// Original copyright notices:
//
//   Bink Audio decoder
//   Copyright (c) 2007-2011 Peter Ross (pross@xvid.org)
//   Copyright (c) 2009 Daniel Verkamp (daniel@drv.nu)
//
//   WMA compatible codec (wma_freqs.c)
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
//
// floatToS16 follows libswresample's C float to s16 conversion
// (audioconvert.c: av_clip_int16(lrintf(x * (1 << 15)))).

#include "video/BinkAudio.h"

#include "core/Libm.h"
#include "video/BinkFile.h"
#include "video/BitReader.h"
#include "video/FloatDct.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>

namespace ma::video {
namespace {

using detail::BitReader;

constexpr int kMaxChannels = 2;                   // MAX_CHANNELS: channels per block
constexpr int kBlockMaxSize = kMaxChannels << 11; // BINK_BLOCK_MAX_SIZE
constexpr int kMaxOverlap = kBlockMaxSize / 16;

// ff_wma_critical_freqs
constexpr std::uint16_t kCriticalFreqs[25] = {
    100,  200,  300,  400,  510,  630,  770,  920,  1080, 1270,  1480,  1720,  2000,
    2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500, 24500,
};

constexpr std::uint8_t kRleLengthTab[16] = {2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 32, 64};

// get_float: a 5-bit exponent, a 23-bit mantissa and a sign.
float getFloat(BitReader& gb) {
    const int power = static_cast<int>(gb.get(5));
    float f = std::ldexp(static_cast<float>(gb.get(23)), power - 23);
    if (gb.get1())
        f = -f;
    return f;
}

} // namespace

struct BinkAudioDecoder::Impl {
    bool versionB = false; // Bink version 'b'
    bool first = true;
    int channels = 0;
    int sampleRate = 0;
    int frameLen = 0;   // transform size (samples)
    int overlapLen = 0; // overlap size (samples)
    int blockSize = 0;
    int numBands = 0;
    float root = 0;
    unsigned bands[26] = {};
    float previous[kMaxChannels][kMaxOverlap] = {}; // coeffs from previous audio block
    float quantTable[96] = {};
    detail::FloatDct3 dct;
    std::vector<float> coeffs; // 4098 (the transform reads one past frameLen)
    std::vector<float> out[kMaxChannels];

    bool decodeBlock(BitReader& gb);
};

// decode_block (DCT): one block of every channel into `out`, with the
// overlap of the previous block blended in.
bool BinkAudioDecoder::Impl::decodeBlock(BitReader& gb) {
    float quant[25];
    gb.skip(2);

    for (int ch = 0; ch < channels; ch++) {
        float* c = coeffs.data();
        if (versionB) {
            if (gb.left() < 64)
                return false;
            c[0] = std::bit_cast<float>(gb.get(32)) * root;
            c[1] = std::bit_cast<float>(gb.get(32)) * root;
        } else {
            if (gb.left() < 58)
                return false;
            c[0] = getFloat(gb) * root;
            c[1] = getFloat(gb) * root;
        }

        if (gb.left() < numBands * 8)
            return false;
        for (int i = 0; i < numBands; i++) {
            const int value = static_cast<int>(gb.get(8));
            quant[i] = quantTable[std::min(value, 95)];
        }

        int k = 0;
        float q = quant[0];

        // parse coefficients
        int i = 2;
        while (i < frameLen) {
            int j;
            if (versionB) {
                j = i + 16;
            } else {
                int v = static_cast<int>(gb.get1());
                if (v) {
                    v = static_cast<int>(gb.get(4));
                    j = i + kRleLengthTab[v] * 8;
                } else {
                    j = i + 8;
                }
            }

            j = std::min(j, frameLen);

            const int width = static_cast<int>(gb.get(4));
            if (width == 0) {
                std::memset(c + i, 0, static_cast<std::size_t>(j - i) * sizeof(float));
                i = j;
                while (bands[k] < static_cast<unsigned>(i))
                    q = quant[k++];
            } else {
                while (i < j) {
                    if (bands[k] == static_cast<unsigned>(i))
                        q = quant[k++];
                    const int coeff = static_cast<int>(gb.get(width));
                    if (coeff) {
                        if (gb.get1())
                            c[i] = -q * static_cast<float>(coeff);
                        else
                            c[i] = q * static_cast<float>(coeff);
                    } else {
                        c[i] = 0.0f;
                    }
                    i++;
                }
            }
        }

        c[0] = static_cast<float>(c[0] / 0.5);
        dct.transform(out[ch].data(), c);
    }

    for (int ch = 0; ch < channels; ch++) {
        const int count = overlapLen * channels;
        float* o = out[ch].data();
        if (!first) {
            int j = ch;
            for (int i = 0; i < overlapLen; i++, j += channels)
                o[i] = (previous[ch][i] * static_cast<float>(count - j) + o[i] * static_cast<float>(j)) /
                       static_cast<float>(count);
        }
        std::memcpy(previous[ch], o + frameLen - overlapLen,
                    static_cast<std::size_t>(overlapLen) * sizeof(float));
    }

    first = false;
    return true;
}

BinkAudioDecoder::BinkAudioDecoder() : m(std::make_unique<Impl>()) {}
BinkAudioDecoder::~BinkAudioDecoder() = default;
BinkAudioDecoder::BinkAudioDecoder(BinkAudioDecoder&&) noexcept = default;
BinkAudioDecoder& BinkAudioDecoder::operator=(BinkAudioDecoder&&) noexcept = default;

// decode_init
bool BinkAudioDecoder::init(int sampleRate, std::uint16_t trackFlags, char revision, std::string* error) {
    const auto fail = [&](std::string message) {
        if (error)
            *error = std::move(message);
        return false;
    };
    if (!(trackFlags & kBinkAudioUseDct))
        return fail("Bink RDFT audio is not supported");
    if (sampleRate <= 0)
        return fail(std::format("invalid sample rate {}", sampleRate));

    auto impl = std::make_unique<Impl>();
    Impl& s = *impl;
    const int channels = (trackFlags & kBinkAudioStereo) ? 2 : 1;

    // determine frame length
    int frameLenBits;
    if (sampleRate < 22050)
        frameLenBits = 9;
    else if (sampleRate < 44100)
        frameLenBits = 10;
    else
        frameLenBits = 11;

    s.versionB = revision == 'b';
    s.channels = channels;
    s.sampleRate = sampleRate;
    s.frameLen = 1 << frameLenBits;
    s.overlapLen = s.frameLen / 16;
    s.blockSize = (s.frameLen - s.overlapLen) * std::min(kMaxChannels, s.channels);
    const int sampleRateHalf = static_cast<int>((sampleRate + 1LL) / 2);
    s.root = static_cast<float>(s.frameLen / (std::sqrt(static_cast<double>(s.frameLen)) * 32768.0));
    for (int i = 0; i < 96; i++) {
        // constant is result of 0.066399999/log10(M_E)
        s.quantTable[i] = libm::exp(static_cast<float>(i) * 0.15289164787221953823f) * s.root;
    }

    // calculate number of bands
    for (s.numBands = 1; s.numBands < 25; s.numBands++)
        if (sampleRateHalf <= kCriticalFreqs[s.numBands - 1])
            break;

    // populate bands data
    s.bands[0] = 2;
    for (int i = 1; i < s.numBands; i++)
        s.bands[i] = static_cast<unsigned>((kCriticalFreqs[i - 1] * s.frameLen / sampleRateHalf) & ~1);
    s.bands[s.numBands] = static_cast<unsigned>(s.frameLen);

    s.first = true;

    const float scale = static_cast<float>(1.0 / (1 << frameLenBits));
    if (!s.dct.init(1 << (frameLenBits - 1), scale))
        return fail("transform setup failed");
    s.coeffs.assign(4098, 0.0f);
    for (auto& o : s.out)
        o.assign(static_cast<std::size_t>(s.frameLen), 0.0f);
    m = std::move(impl);
    return true;
}

int BinkAudioDecoder::sampleRate() const {
    return m->sampleRate;
}
int BinkAudioDecoder::channels() const {
    return m->channels;
}
int BinkAudioDecoder::blockSamples() const {
    return m->channels ? m->blockSize / std::min(m->channels, kMaxChannels) : 0;
}

// binkaudio_receive_frame, for a whole packet: blocks follow one another,
// each starting at a 32-bit boundary, until the packet ends exactly.
bool BinkAudioDecoder::decodePacket(std::span<const std::byte> packet, std::vector<float>& out,
                                    std::string* error) {
    Impl& s = *m;
    if (s.channels == 0) {
        if (error)
            *error = "decoder not initialised";
        return false;
    }
    if (packet.size() < 4) {
        if (error)
            *error = "packet is too small";
        return false;
    }
    BitReader gb(std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
    gb.skip(32); // the reported decoded size

    const int samples = blockSamples();
    for (;;) {
        if (!s.decodeBlock(gb)) {
            if (error)
                *error = "incomplete packet";
            return false;
        }
        // get_bits_align32
        const int n = static_cast<int>((-gb.count()) & 31);
        if (n)
            gb.skip(n);
        const std::size_t base = out.size();
        out.resize(base + static_cast<std::size_t>(samples) * static_cast<std::size_t>(s.channels));
        float* dst = out.data() + base;
        for (int i = 0; i < samples; i++)
            for (int ch = 0; ch < s.channels; ch++)
                *dst++ = s.out[ch][static_cast<std::size_t>(i)];
        if (!gb.left())
            return true;
    }
}

void BinkAudioDecoder::flush() {
    m->first = true;
}

std::int16_t floatToS16(float sample) {
    const float v = sample * static_cast<float>(1 << 15);
    if (!(v == v))
        return -32768; // NaN, as x86's conversion gives
    const float r = std::nearbyint(std::clamp(v, -40000.0f, 40000.0f));
    return static_cast<std::int16_t>(std::clamp(r, -32768.0f, 32767.0f));
}

void floatToS16(std::span<const float> in, std::span<std::int16_t> out) {
    const std::size_t n = std::min(in.size(), out.size());
    for (std::size_t i = 0; i < n; ++i)
        out[i] = floatToS16(in[i]);
}

} // namespace ma::video
