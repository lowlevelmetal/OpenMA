#include "xgfx/Xbe.h"

#include "core/File.h"
#include "core/StringUtil.h"

#include <format>
#include <system_error>

namespace ma::xgfx {

namespace {

constexpr std::size_t kBaseAddressOffset = 0x104;
constexpr std::size_t kSectionCountOffset = 0x11C;
constexpr std::size_t kSectionHeadersOffset = 0x120;
constexpr std::size_t kHeaderMinimum = 0x178;
constexpr std::size_t kSectionHeaderSize = 0x38;
constexpr std::uint32_t kMaxSections = 256;

std::uint32_t u32(const std::vector<std::byte>& b, std::size_t offset) {
    return loadLE<std::uint32_t>(b.data() + offset);
}

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

} // namespace

std::optional<XbeImage> XbeImage::parse(std::vector<std::byte> bytes, std::string* error) {
    XbeImage x;
    if (bytes.size() < kHeaderMinimum || bytes[0] != std::byte{'X'} || bytes[1] != std::byte{'B'} ||
        bytes[2] != std::byte{'E'} || bytes[3] != std::byte{'H'}) {
        fail(error, "not an XBE (no XBEH header)");
        return std::nullopt;
    }
    x.m_base = u32(bytes, kBaseAddressOffset);
    const std::uint32_t count = u32(bytes, kSectionCountOffset);
    const std::uint32_t headersVa = u32(bytes, kSectionHeadersOffset);
    if (count == 0 || count > kMaxSections || headersVa < x.m_base) {
        fail(error, std::format("XBE: bad section table ({} sections at 0x{:x})", count, headersVa));
        return std::nullopt;
    }
    // The headers are mapped at the base address: VA - base is the offset.
    const std::size_t table = headersVa - x.m_base;
    if (table + std::size_t{count} * kSectionHeaderSize > bytes.size()) {
        fail(error, "XBE: section table outside the file");
        return std::nullopt;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t h = table + std::size_t{i} * kSectionHeaderSize;
        XbeSection s;
        s.virtualAddress = u32(bytes, h + 4);
        s.virtualSize = u32(bytes, h + 8);
        s.rawAddress = u32(bytes, h + 12);
        s.rawSize = u32(bytes, h + 16);
        const std::uint32_t nameVa = u32(bytes, h + 20);
        if (std::size_t{s.rawAddress} + s.rawSize > bytes.size()) {
            fail(error, std::format("XBE: section {} data outside the file", i));
            return std::nullopt;
        }
        if (nameVa >= x.m_base && nameVa - x.m_base < bytes.size()) {
            for (std::size_t o = nameVa - x.m_base;
                 o < bytes.size() && bytes[o] != std::byte{0} && s.name.size() < 64; ++o)
                s.name.push_back(static_cast<char>(bytes[o]));
        }
        x.m_sections.push_back(std::move(s));
    }
    x.m_bytes = std::move(bytes);
    return x;
}

std::optional<XbeImage> XbeImage::load(const std::filesystem::path& path, std::string* error) {
    auto bytes = file::readBinary(path);
    if (!bytes) {
        fail(error, "cannot read " + str::fromPath(path));
        return std::nullopt;
    }
    return parse(std::move(*bytes), error);
}

std::optional<std::filesystem::path> XbeImage::findGameXbe(const std::filesystem::path& folder) {
    // Iterated with error codes throughout (a range-for's increment throws).
    std::error_code ec;
    std::optional<std::filesystem::path> xbe;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fileEc;
        if (!it->is_regular_file(fileEc))
            continue;
        const std::string name = str::fromPath(it->path().filename());
        if (str::iequals(name, "default.bak"))
            return it->path();
        if (str::iequals(name, "default.xbe"))
            xbe = it->path();
    }
    return xbe;
}

std::span<const std::byte> XbeImage::read(std::uint32_t va, std::size_t size) const {
    for (const XbeSection& s : m_sections) {
        if (va < s.virtualAddress)
            continue;
        const std::uint64_t offset = std::uint64_t{va} - s.virtualAddress;
        if (offset <= s.rawSize && size <= s.rawSize - offset) // no wrap for any size
            return std::span<const std::byte>(m_bytes).subspan(
                s.rawAddress + static_cast<std::size_t>(offset), size);
    }
    return {};
}

} // namespace ma::xgfx
