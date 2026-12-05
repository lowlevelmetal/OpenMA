#pragma once

// A bounds-checked little-endian cursor over a byte span, standing in for the
// read callback the original's stream readers call (StreamIO reads that
// fail at the end of the file).

#include "core/File.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace ma::moe::detail {

class ByteReader {
public:
    explicit ByteReader(std::span<const std::byte> data) : m_data(data) {}

    std::size_t offset() const { return m_pos; }
    std::size_t remaining() const { return m_data.size() - m_pos; }

    bool read(void* out, std::size_t n) {
        if (n > remaining())
            return false;
        if (n)
            std::memcpy(out, m_data.data() + m_pos, n);
        m_pos += n;
        return true;
    }

    bool u32(std::uint32_t& out) {
        if (remaining() < 4)
            return false;
        out = loadLE<std::uint32_t>(m_data.data() + m_pos);
        m_pos += 4;
        return true;
    }

    // A view of the next n bytes, consumed.
    bool bytes(std::size_t n, std::span<const std::byte>& out) {
        if (n > remaining())
            return false;
        out = m_data.subspan(m_pos, n);
        m_pos += n;
        return true;
    }

private:
    std::span<const std::byte> m_data;
    std::size_t m_pos = 0;
};

} // namespace ma::moe::detail
