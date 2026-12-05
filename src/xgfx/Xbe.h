#pragma once

// Reads data out of the game's executable (XBE) by Xbox virtual address.
//
// The executable is only ever read as data: xgfx takes the vertex programs
// and pixel shader definitions the game embeds in .data from the user's own
// copy (EmbeddedShaders.h), so that none of their bytes are in OpenMA. This
// reads the XBE header and section table (the image header's base address,
// section count and section header address, and each section's virtual
// address and size and file offset and size, as publicly documented for the
// XBE format) and nothing else: no signature, certificate key or protection
// is looked at.
//
// TODO(vfs): read default.bak/default.xbe from the mounted game source once
// the vfs module exists (disc images included); for now a folder of the
// disc's files is read directly.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::xgfx {

struct XbeSection {
    std::string name;
    std::uint32_t virtualAddress = 0;
    std::uint32_t virtualSize = 0;
    std::uint32_t rawAddress = 0; // file offset
    std::uint32_t rawSize = 0;
};

class XbeImage {
public:
    // Parses an XBE held in memory. Fails (nullopt, `error` filled) on a
    // missing "XBEH" magic, a truncated header or section table, or a section
    // whose file data lies outside the image.
    static std::optional<XbeImage> parse(std::vector<std::byte> bytes, std::string* error = nullptr);
    static std::optional<XbeImage> load(const std::filesystem::path& path, std::string* error = nullptr);

    // The original executable in a folder holding the disc's files:
    // default.bak when present (the unpatched original kept next to a
    // media-patched default.xbe), else default.xbe; names are matched
    // without regard to case, as the Xbox does.
    static std::optional<std::filesystem::path> findGameXbe(const std::filesystem::path& folder);

    std::uint32_t baseAddress() const { return m_base; }
    const std::vector<XbeSection>& sections() const { return m_sections; }

    // `size` bytes of section data at virtual address `va`; empty when the
    // range is not wholly inside one section's file data (bytes the loader
    // zero-fills are not data of the file).
    std::span<const std::byte> read(std::uint32_t va, std::size_t size) const;

private:
    std::vector<std::byte> m_bytes;
    std::uint32_t m_base = 0;
    std::vector<XbeSection> m_sections;
};

} // namespace ma::xgfx
