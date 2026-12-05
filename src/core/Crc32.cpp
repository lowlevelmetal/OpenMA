#include "core/Crc32.h"

#include <array>

namespace ma::crc32 {
namespace {

// MA 0x1c2c0 Crc32Table::Crc32Table builds the usual reflected table.
constexpr std::array<std::uint32_t, 256> makeTable() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit)
            c = (c & 1u) ? (c >> 1) ^ 0xEDB88320u : (c >> 1);
        table[i] = c;
    }
    return table;
}

constexpr std::array<std::uint32_t, 256> kTable = makeTable();

constexpr std::uint32_t step(std::uint32_t crc, std::uint8_t byte) {
    return (crc >> 8) ^ kTable[(crc ^ byte) & 0xFFu];
}

} // namespace

std::uint32_t update(std::span<const std::byte> data, std::uint32_t crc) {
    for (std::byte b : data)
        crc = step(crc, static_cast<std::uint8_t>(b));
    return crc;
}

std::uint32_t update(std::string_view bytes, std::uint32_t crc) {
    for (char c : bytes)
        crc = step(crc, static_cast<std::uint8_t>(c));
    return crc;
}

std::uint32_t hashString(std::string_view s, std::uint32_t crc) { return update(s, crc); }

std::uint32_t hashStringNoCase(std::string_view s, std::uint32_t crc) {
    for (char c : s) {
        auto b = static_cast<std::uint8_t>(c);
        if (b >= 'A' && b <= 'Z')
            b = static_cast<std::uint8_t>(b + ('a' - 'A'));
        crc = step(crc, b);
    }
    return crc;
}

std::uint32_t hashName(std::string_view name, bool noCase) {
    if (name.empty())
        return 0;
    return noCase ? hashStringNoCase(name) : hashString(name);
}

std::uint32_t zlibCrc32(std::span<const std::byte> data, std::uint32_t crc) {
    return ~update(data, ~crc);
}

} // namespace ma::crc32
