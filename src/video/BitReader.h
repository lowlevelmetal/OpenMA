// Little-endian bit reader with the semantics of FFmpeg's get_bits.h
// (BITSTREAM_READER_LE, the checked reader), as the Bink decoders use it.
//
// Translated from FFmpeg n7.1 (libavcodec/get_bits.h). Original notice:
//
//   Copyright (c) 2004 Michael Niedermayer <michaelni@gmx.at>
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
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ma::video::detail {

// Reads bits first-bit-in-the-lowest-position from a byte buffer. Reading
// past the end yields zero bits (FFmpeg's packets carry zeroed padding) and
// the position stops 8 bits past the end, as the checked reader's does, so
// left() can go down to -8.
class BitReader {
public:
    BitReader() = default;
    explicit BitReader(std::span<const std::uint8_t> data) { init(data); }

    void init(std::span<const std::uint8_t> data) {
        m_buf = data.data();
        m_bytes = data.size();
        m_sizeBits = static_cast<std::int64_t>(data.size()) * 8;
        m_index = 0;
    }

    // The next n (0..32) bits without consuming them.
    std::uint32_t peek(int n) const {
        if (n <= 0)
            return 0;
        const std::size_t byte = static_cast<std::size_t>(m_index >> 3);
        std::uint64_t v = 0;
        if (byte + 8 <= m_bytes) {
            for (int i = 7; i >= 0; --i)
                v = (v << 8) | m_buf[byte + static_cast<std::size_t>(i)];
        } else {
            for (int i = 7; i >= 0; --i) {
                const std::size_t b = byte + static_cast<std::size_t>(i);
                v = (v << 8) | (b < m_bytes ? m_buf[b] : 0u);
            }
        }
        v >>= (m_index & 7);
        return static_cast<std::uint32_t>(v & ((n >= 32) ? 0xFFFFFFFFull : ((1ull << n) - 1)));
    }
    void skip(int n) { m_index = std::min(m_index + n, m_sizeBits + 8); }
    // get_bits / get_bits_long
    std::uint32_t get(int n) {
        const std::uint32_t v = peek(n);
        skip(n);
        return v;
    }
    // get_bits1
    std::uint32_t get1() { return get(1); }
    // get_bits_count
    std::int64_t count() const { return m_index; }
    // get_bits_left
    std::int64_t left() const { return m_sizeBits - m_index; }
    std::int64_t sizeBits() const { return m_sizeBits; }

private:
    const std::uint8_t* m_buf = nullptr;
    std::size_t m_bytes = 0;
    std::int64_t m_sizeBits = 0;
    std::int64_t m_index = 0;
};

} // namespace ma::video::detail
