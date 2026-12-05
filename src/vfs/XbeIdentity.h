#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace ma::vfs {

// Which title an Xbox executable (XBE) belongs to, read from its certificate
// as data: OpenMA never loads or runs the executable. Only the identifying
// fields are read (no keys, no media or region flags).
struct XbeIdentity {
    std::uint32_t titleId = 0; // MechAssault: 0x4D530017 ("MS" 0x0017)
    std::string titleName;     // UTF-8, from the certificate's UTF-16 name
    std::uint32_t version = 0; // the certificate's title version
    std::uint32_t diskNumber = 0;
};

// The first bytes of an XBE: its image header holds the certificate (a few
// kilobytes are enough). Returns std::nullopt (and sets `error`) when they
// are not an XBE or are cut short.
std::optional<XbeIdentity> readXbeIdentity(std::span<const std::byte> header, std::string* error = nullptr);

// Formats a title id as publisher letters and game number, "MS-023" for
// 0x4D530017 (the number is decimal).
std::string formatTitleId(std::uint32_t titleId);

} // namespace ma::vfs
