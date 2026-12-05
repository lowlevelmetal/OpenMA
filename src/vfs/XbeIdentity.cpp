#include "vfs/XbeIdentity.h"

#include "core/File.h"

#include <format>

namespace ma::vfs {
namespace {

// XBE image header: magic "XBEH", base address at 0x104, certificate
// address at 0x118 (both virtual addresses of the loaded headers).
constexpr std::size_t kBaseAddress = 0x104;
constexpr std::size_t kCertificateAddress = 0x118;
// Certificate: size, time stamp, title id, title name (40 UTF-16 units),
// ..., disk number at 0xA8, version at 0xAC.
constexpr std::size_t kTitleId = 0x08;
constexpr std::size_t kTitleName = 0x0C;
constexpr std::size_t kTitleNameUnits = 40;
constexpr std::size_t kDiskNumber = 0xA8;
constexpr std::size_t kVersion = 0xAC;
constexpr std::size_t kCertificateMin = 0xB0;

void setError(std::string* error, std::string msg) {
    if (error)
        *error = std::move(msg);
}

void appendUtf8(std::string& out, std::uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

} // namespace

std::optional<XbeIdentity> readXbeIdentity(std::span<const std::byte> header, std::string* error) {
    if (header.size() < kCertificateAddress + 4 || header[0] != std::byte{'X'} ||
        header[1] != std::byte{'B'} || header[2] != std::byte{'E'} || header[3] != std::byte{'H'}) {
        setError(error, "not an Xbox executable (no XBEH header)");
        return std::nullopt;
    }
    const std::uint32_t base = loadLE<std::uint32_t>(header.data() + kBaseAddress);
    const std::uint32_t certAddress = loadLE<std::uint32_t>(header.data() + kCertificateAddress);
    if (certAddress < base || std::uint64_t(certAddress - base) + kCertificateMin > header.size()) {
        setError(error, "the XBE certificate lies outside the image header");
        return std::nullopt;
    }
    const std::byte* cert = header.data() + (certAddress - base);
    if (loadLE<std::uint32_t>(cert) < kCertificateMin) {
        setError(error, "the XBE certificate is too short");
        return std::nullopt;
    }
    XbeIdentity id;
    id.titleId = loadLE<std::uint32_t>(cert + kTitleId);
    id.diskNumber = loadLE<std::uint32_t>(cert + kDiskNumber);
    id.version = loadLE<std::uint32_t>(cert + kVersion);
    for (std::size_t i = 0; i < kTitleNameUnits; ++i) {
        const std::uint16_t unit = loadLE<std::uint16_t>(cert + kTitleName + 2 * i);
        if (unit == 0)
            break;
        // Surrogates do not occur in titles; they are shown as '?'.
        appendUtf8(id.titleName, unit >= 0xD800 && unit < 0xE000 ? '?' : unit);
    }
    return id;
}

std::string formatTitleId(std::uint32_t titleId) {
    const auto letter = [](std::uint32_t c) { return c >= 0x20 && c < 0x7F ? static_cast<char>(c) : '?'; };
    return std::format("{}{}-{:03}", letter(titleId >> 24), letter((titleId >> 16) & 0xFF), titleId & 0xFFFF);
}

} // namespace ma::vfs
