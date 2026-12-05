#pragma once

// The engine's CRC-32 (mgCore): the reflected 0xEDB88320 polynomial with an
// initial value of 0xFFFFFFFF and NO final inversion, so the result is the
// bitwise complement of the usual zlib/PNG CRC-32. Every name hash in the game
// uses it: archive paths, class ids, attribute keys, sound event names, INI
// keys, launch-data keys, and the block and file checksums of the archives.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ma::crc32 {

inline constexpr std::uint32_t kSeed = 0xFFFFFFFFu;

// MA 0x1c210 Crc32::HashBuf: crc = (crc >> 8) ^ T[(crc ^ byte) & 0xFF] per byte.
std::uint32_t update(std::span<const std::byte> data, std::uint32_t crc = kSeed);
std::uint32_t update(std::string_view bytes, std::uint32_t crc = kSeed);

// MA 0x1c250 Crc32::HashStr: the same over the bytes of a string (the original
// stops at the terminating NUL; a std::string_view is taken as given).
std::uint32_t hashString(std::string_view s, std::uint32_t crc = kSeed);

// MA 0x1c280 Crc32::HashStrNoCase: each byte goes through the C runtime's
// tolower() in the "C" locale first, which changes only 'A'..'Z'.
std::uint32_t hashStringNoCase(std::string_view s, std::uint32_t crc = kSeed);

// MA 0x1d110 HashName: 0 for an empty name, otherwise hashString or
// hashStringNoCase from the seed.
std::uint32_t hashName(std::string_view name, bool noCase);

// The standard zlib CRC-32 (final inversion applied). NAL's packet checksum
// (MA 0x1c0bb0) uses this form; the engine's own hashes do not.
std::uint32_t zlibCrc32(std::span<const std::byte> data, std::uint32_t crc = 0);

} // namespace ma::crc32
